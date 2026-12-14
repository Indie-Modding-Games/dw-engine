"""The style rules and documents the skin look check reads (packages/tooling/ci/skin_look.py): RCSS rules with the
look categories they set, RML elements with their ancestors and earlier siblings, and the match of one on the other.
"""

from __future__ import annotations

import re
from collections.abc import Callable
from dataclasses import dataclass, field
from html.parser import HTMLParser

CATEGORIES = {
    "color": {"color"},
    "fill": {"background", "background-color", "decorator", "box-shadow", "image-color"},
    "frame": {"border", "border-color", "border-top", "border-bottom", "border-left", "border-right",
              "border-width", "border-top-color", "border-bottom-color", "border-left-color", "border-right-color",
              "border-radius", "border-top-width", "border-bottom-width", "border-left-width",
              "border-right-width"},
    "font": {"font-family", "font-effect", "font-weight"},
}
PROP_CAT = {prop: cat for cat, props in CATEGORIES.items() for prop in props}
COMPOUND_TOKEN = re.compile(r"(#[\w-]+)|(\.[\w-]+)|(::?[\w-]+(?:\([^)]*\))?)|(\[[^\]]*\])|([a-zA-Z_][\w-]*|\*)")
VOID = {"img", "input", "br", "link", "meta", "hr", "col"}


@dataclass(frozen=True)
class Compound:
    tag: str | None
    id: str | None
    classes: tuple[str, ...]
    pseudo: tuple[str, ...]


@dataclass
class Selector:
    text: str
    parts: list[tuple[str, Compound]]  # (combinator to the previous compound, compound)

    @property
    def subject(self) -> Compound:
        return self.parts[-1][1]

    def specificity(self) -> tuple[int, int, int]:
        ids = sum(1 for _, c in self.parts if c.id)
        classes = sum(len(c.classes) + len(c.pseudo) for _, c in self.parts)
        tags = sum(1 for _, c in self.parts if c.tag and c.tag != "*")
        return ids, classes, tags


@dataclass
class Rule:
    sheet: str
    selector: Selector
    cats: dict[str, str]
    display: str | None = None
    order: int = 0

    def keys(self) -> set[str]:
        subject = self.selector.subject
        keys = {"." + c for c in subject.classes}
        keys |= {"#" + subject.id} if subject.id else set()
        keys |= {subject.tag} if subject.tag and subject.tag != "*" else set()
        return keys


def parse_compound(text: str) -> Compound:
    tag, ident, classes, pseudo = None, None, [], []
    for m in COMPOUND_TOKEN.finditer(text):
        if m.group(1):
            ident = m.group(1)[1:]
        elif m.group(2):
            classes.append(m.group(2)[1:])
        elif m.group(3) or m.group(4):
            pseudo.append(m.group(3) or m.group(4))
        elif m.group(5):
            tag = m.group(5).lower()
    return Compound(tag, ident, tuple(classes), tuple(pseudo))


def parse_selector(text: str) -> Selector | None:
    text = re.sub(r"\s*([>+~])\s*", r" \1 ", text.strip())
    parts: list[tuple[str, Compound]] = []
    combinator = ""
    for token in text.split():
        if token in (">", "+", "~"):
            combinator = token
            continue
        parts.append((combinator if parts else "", parse_compound(token)))
        combinator = " "
    return Selector(text, parts) if parts else None


def matching_brace(text: str, start: int) -> int:
    depth = 0
    for i in range(start, len(text)):
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        if depth == 0 and text[i] == "}":
            return i
    return len(text)


def declarations(body: str) -> tuple[dict[str, str], str | None]:
    cats: dict[str, str] = {}
    display = None
    for declaration in body.split(";"):
        prop, colon, value = declaration.partition(":")
        prop = prop.strip().lower()
        if not colon:
            continue
        display = value.strip() if prop == "display" else display
        cat = PROP_CAT.get(prop)
        if cat and cat not in cats:
            cats[cat] = value.strip()
    return cats, display


def parse_rcss(text: str, sheet: str) -> list[Rule]:
    """The rules of a sheet, those inside @media too; other at-rules (@keyframes, @spritesheet) are skipped."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    rules: list[Rule] = []
    pos = 0
    while (brace := text.find("{", pos)) >= 0:
        prelude = text[pos:brace].strip()
        end = matching_brace(text, brace)
        body = text[brace + 1:end]
        pos = end + 1
        if prelude.startswith("@media"):
            rules += parse_rcss(body, sheet)
        elif not prelude.startswith("@"):
            cats, display = declarations(body)
            selectors = [parse_selector(part) for part in prelude.split(",")]
            rules += [Rule(sheet, selector, cats, display) for selector in selectors if selector]
    return rules


@dataclass
class Element:
    tag: str
    id: str | None
    classes: set[str]
    parent: Element | None
    line: int
    extra: set[str] = field(default_factory=set)  # the skin's document_classes
    prev: list[Element] = field(default_factory=list)  # earlier siblings, nearest last

    def name(self) -> str:
        return self.tag + (f"#{self.id}" if self.id else "") + "".join(f".{c}" for c in sorted(self.classes))

    def all_classes(self) -> set[str]:
        return self.classes | self.extra

    def keys(self) -> set[str]:
        return {self.tag} | {"." + c for c in self.all_classes()} | ({"#" + self.id} if self.id else set())


class RmlParser(HTMLParser):
    """The elements of a document's body and the sheets its head links."""

    def __init__(self) -> None:
        super().__init__(convert_charrefs=True)
        self.elements: list[Element] = []
        self.stack: list[Element] = []
        self.links: list[str] = []
        self.in_body = False
        self.children: dict[int, list[Element]] = {}

    def make(self, tag: str, attrs: list[tuple[str, str | None]]) -> Element | None:
        a = {k: (v or "") for k, v in attrs}
        if tag == "link" and a.get("href", "").endswith(".rcss"):
            self.links.append(a["href"])
        self.in_body |= tag == "body"
        if not self.in_body:
            return None
        parent = self.stack[-1] if self.stack else None
        element = Element(tag, a.get("id") or None, set(a.get("class", "").split()), parent, self.getpos()[0])
        siblings = self.children.setdefault(id(parent), [])
        element.prev = list(siblings)
        siblings.append(element)
        self.elements.append(element)
        return element

    def handle_starttag(self, tag, attrs):
        element = self.make(tag, attrs)
        if element is not None and tag not in VOID:
            self.stack.append(element)

    def handle_startendtag(self, tag, attrs):
        self.make(tag, attrs)

    def handle_endtag(self, tag):
        for i in range(len(self.stack) - 1, -1, -1):
            if self.stack[i].tag == tag:
                del self.stack[i:]
                return


def parse_rml(text: str) -> RmlParser:
    parser = RmlParser()
    parser.feed(text)
    return parser


@dataclass(frozen=True)
class Match:
    ok: bool
    anchored: bool = False
    states: tuple[str, ...] = ()


NO_MATCH = Match(False)


class Matcher:
    """Matches selectors on elements. A class the element may get at run time (is_state) counts as a state, like a
    pseudo-class: the rule may apply. A rule is anchored on an element when its subject names the element's tag, id
    or one of its classes."""

    def __init__(self, is_state: Callable[[str], bool]) -> None:
        self.is_state = is_state

    def excluded(self, pseudo: str, element: Element) -> bool | None:
        """For a :not(): True when it rules the element out, None when it always holds, False when it is a state."""
        inner = parse_compound(pseudo[5:-1])
        if (inner.id and inner.id == element.id) or (inner.tag and inner.tag == element.tag) \
                or any(c in element.all_classes() for c in inner.classes):
            return True
        return False if any(self.is_state(c) for c in inner.classes) else None

    def compound(self, c: Compound, element: Element) -> Match:
        if (c.tag and c.tag != "*" and c.tag != element.tag) or (c.id and c.id != element.id):
            return NO_MATCH
        anchored = bool((c.tag and c.tag != "*") or c.id)
        states = []
        for pseudo in c.pseudo:
            excluded = self.excluded(pseudo, element) if pseudo.startswith(":not(") else False
            if excluded:
                return NO_MATCH
            states += [pseudo] if excluded is False else []
        for cls in c.classes:
            if cls not in element.all_classes() and not self.is_state(cls):
                return NO_MATCH
            anchored |= cls in element.all_classes()
            states += [] if cls in element.all_classes() else ["." + cls]
        return Match(True, anchored, tuple(sorted(states)))

    def related(self, combinator: str, want: Compound, node: Element) -> tuple[Element | None, tuple[str, ...]]:
        """The element the combinator reaches from node that matches want, and that match's states."""
        if combinator in ("+", "~"):
            pool = node.prev[-1:] if combinator == "+" else list(reversed(node.prev))
        else:
            pool = []
            parent = node.parent
            while parent is not None and (combinator != ">" or not pool):
                pool.append(parent)
                parent = parent.parent
        for candidate in pool:
            found = self.compound(want, candidate)
            if found.ok:
                return candidate, found.states
        return None, ()

    def selector(self, selector: Selector, element: Element) -> Match:
        subject = self.compound(selector.subject, element)
        if not subject.ok:
            return NO_MATCH
        states = list(subject.states)
        node: Element | None = element
        for i in range(len(selector.parts) - 1, 0, -1):
            node, found = self.related(selector.parts[i][0], selector.parts[i - 1][1], node)
            if node is None:
                return NO_MATCH
            states += found
        return Match(True, subject.anchored, tuple(sorted(set(states))))
