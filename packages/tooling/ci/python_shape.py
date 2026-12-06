"""The shape of a Python source (apps/docs/architecture/modules.md#limits): its functions with their length, nesting
and cognitive complexity, and its classes with their members, the same measures cpp_shape.py takes of C++.
"""

from __future__ import annotations

import ast

from cpp_shape import Function, Shape

NESTING = (ast.If, ast.For, ast.AsyncFor, ast.While, ast.Try, ast.With, ast.AsyncWith, ast.Match)
BRANCHES = (ast.If, ast.For, ast.AsyncFor, ast.While, ast.ExceptHandler, ast.Match, ast.IfExp)
NESTS_BRANCHES = (*BRANCHES, ast.Lambda)
FUNCTIONS = (ast.FunctionDef, ast.AsyncFunctionDef)


def is_elif(parent: ast.AST, child: ast.AST) -> bool:
    return isinstance(parent, ast.If) and isinstance(child, ast.If) and parent.orelse == [child]


def deepest(node: ast.AST, depth: int = 0) -> int:
    """The deepest nesting of blocks under node (an elif as deep as its if), not counting the functions in it."""
    found = depth
    for child in ast.iter_child_nodes(node):
        if isinstance(child, FUNCTIONS):
            continue
        nested = isinstance(child, NESTING) and not is_elif(node, child)
        found = max(found, deepest(child, depth + nested))
    return found


def has_else(node: ast.AST) -> bool:
    return isinstance(node, ast.If) and bool(node.orelse) and not is_elif(node, node.orelse[0])


def cost(node: ast.AST, child: ast.AST, nesting: int) -> int:
    if is_elif(node, child):
        return 1 + has_else(child)
    if isinstance(child, BRANCHES):
        return 1 + nesting + has_else(child)
    return int(isinstance(child, ast.BoolOp))


def cognitive(node: ast.AST, nesting: int = 0) -> int:
    """Sonar's cognitive complexity: a branch costs one more for each block it is nested in."""
    total = 0
    for child in ast.iter_child_nodes(node):
        if isinstance(child, FUNCTIONS):
            continue
        total += cost(node, child, nesting)
        inner = nesting if is_elif(node, child) else nesting + isinstance(child, NESTS_BRANCHES)
        total += cognitive(child, inner)
    return total


def shape_of(text: str) -> Shape:
    shape = Shape()
    try:
        tree = ast.parse(text)
    except SyntaxError:
        return shape
    for node in ast.walk(tree):
        if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef)):
            length = (node.end_lineno or node.lineno) - node.lineno + 1
            shape.functions.append(Function(node.name, node.lineno, length, deepest(node), cognitive(node)))
        elif isinstance(node, ast.ClassDef):
            members = [child for child in node.body if isinstance(child, (*FUNCTIONS, ast.Assign, ast.AnnAssign))]
            shape.classes.append((node.name, node.lineno, len(members)))
    return shape
