#include <ByteReader.hpp>
#include <DuelCards.hpp>

#include <format>
#include <utility>

namespace dwe::formats::duel {

namespace {

constexpr std::size_t HeaderSize = 8;
constexpr std::size_t NameOffset = 3;
constexpr std::size_t NameSize = 0x16;
constexpr std::size_t TextLineSize = 0x15;
constexpr std::size_t AttackSize = 0x1C;
constexpr std::size_t AttackNameOffset = 6;
constexpr std::size_t ConditionSize = 0x20;
constexpr std::size_t ActionSize = 0x10;
constexpr std::size_t ConditionCount = 2;
constexpr std::size_t ActionCount = 3;

// The creature record.
namespace creature {
constexpr std::size_t RewardRank = 0x19;
constexpr std::size_t Attribute = 0x1A;
constexpr std::size_t DpCost = 0x1B;
constexpr std::size_t DpBonus = 0x1C;
constexpr std::size_t Unknown1D = 0x1D;
constexpr std::size_t Hp = 0x1E;
constexpr std::size_t Attacks = 0x20;
constexpr std::size_t Conditions = 0x74;
constexpr std::size_t Actions = 0xB4;
constexpr std::size_t CrossEffect = 0xE4;
constexpr std::size_t SupportIcon = 0xE6;
constexpr std::size_t Text = 0xE7;
constexpr std::size_t Unknown13B = 0x13B;
} // namespace creature

// The option record.
namespace option {
constexpr std::size_t RewardRank = 0x19;
constexpr std::size_t Unknown1A = 0x1A;
constexpr std::size_t Conditions = 0x1C;
constexpr std::size_t Actions = 0x5C;
constexpr std::size_t SupportIcon = 0x8C;
constexpr std::size_t Text = 0x8D;
constexpr std::size_t UnknownE1 = 0xE1;
} // namespace option

// The evolve record.
namespace evolve {
constexpr std::size_t RewardRank = 0x19;
constexpr std::size_t Effect = 0x1A;
constexpr std::size_t Text = 0x1B;
constexpr std::size_t Unknown6F = 0x6F;
} // namespace evolve

// The deck record.
namespace deck {
constexpr std::size_t Name = 0x3C;
constexpr std::size_t NameSize = 0x13;
constexpr std::size_t Owner = 0x4F;
constexpr std::size_t OwnerSize = 0x15;
constexpr std::size_t CpuStyle = 0x64;
constexpr std::size_t StageArg = 0x69;
constexpr std::size_t Stage = 0x6A;
constexpr std::size_t PrizePack = 0x6B;
constexpr std::size_t PartnerArmor = 0x6D;
} // namespace deck

std::int8_t s8(const ByteReader& reader, std::size_t offset) {
  return static_cast<std::int8_t>(*reader.u8(offset));
}

std::int16_t s16(const ByteReader& reader, std::size_t offset) {
  return static_cast<std::int16_t>(*reader.u16(offset));
}

// A fixed-size text field: up to its first NUL, or all of it when it has none.
std::string fixedText(const ByteReader& reader, std::size_t offset, std::size_t size) {
  const std::string_view field = *reader.chars(offset, size);
  return std::string{field.substr(0, field.find('\0'))};
}

std::array<std::string, 4> textLines(const ByteReader& reader, std::size_t offset) {
  std::array<std::string, 4> lines;
  for (std::size_t i = 0; i < lines.size(); ++i) {
    lines[i] = fixedText(reader, offset + (i * TextLineSize), TextLineSize);
  }
  return lines;
}

EffectOperand operand(const ByteReader& reader, std::size_t sources, std::size_t values,
                      std::size_t index) {
  return {.source = s16(reader, sources + (index * 2)), .value = s16(reader, values + (index * 2))};
}

// A condition: s8 active, s16 sources[6] at 2, s16 values[6] at 14, s8 compare at 26, s8 ops[4]
// at 27.
EffectCondition condition(const ByteReader& reader, std::size_t at) {
  EffectCondition read;
  for (std::size_t i = 0; i < read.operands.size(); ++i) {
    read.operands[i] = operand(reader, at + 2, at + 14, i);
  }
  read.compare = *reader.u8(at + 26);
  for (std::size_t i = 0; i < read.ops.size(); ++i) {
    read.ops[i] = *reader.u8(at + 27 + i);
  }
  return read;
}

// An action: s8 active, s8 kind, s16 sources[3] at 2, s16 values[3] at 8, s8 ops[2] at 14.
EffectAction action(const ByteReader& reader, std::size_t at) {
  EffectAction read;
  read.kind = *reader.u8(at + 1);
  for (std::size_t i = 0; i < read.operands.size(); ++i) {
    read.operands[i] = operand(reader, at + 2, at + 8, i);
  }
  for (std::size_t i = 0; i < read.ops.size(); ++i) {
    read.ops[i] = *reader.u8(at + 14 + i);
  }
  return read;
}

EffectProgram program(const ByteReader& reader, std::size_t conditions, std::size_t actions) {
  EffectProgram read;
  for (std::size_t i = 0; i < ConditionCount; ++i) {
    const std::size_t at = conditions + (i * ConditionSize);
    if (*reader.u8(at) != 0) {
      read.conditions.push_back(condition(reader, at));
    }
  }
  for (std::size_t i = 0; i < ActionCount; ++i) {
    const std::size_t at = actions + (i * ActionSize);
    if (*reader.u8(at) != 0) {
      read.actions.push_back(action(reader, at));
    }
  }
  return read;
}

struct RecordContext {
  std::uint16_t id;
  std::vector<std::string>& warnings;
};

// Reports a byte the reader keeps no field for when it is not zero.
void expectZero(const ByteReader& reader, std::size_t offset, std::size_t count,
                const RecordContext& context) {
  for (std::size_t i = 0; i < count; ++i) {
    if (const std::uint8_t value = *reader.u8(offset + i); value != 0) {
      context.warnings.push_back(
          std::format("card {}: byte 0x{:x} is 0x{:02x}, not zero", context.id, offset + i, value));
    }
  }
}

Card readCreature(const ByteReader& reader, const RecordContext& context) {
  Card card;
  card.id = context.id;
  card.kind = CardKind::Creature;
  card.name = fixedText(reader, NameOffset, NameSize);
  card.rewardRank = *reader.u8(creature::RewardRank);
  const std::uint8_t attribute = *reader.u8(creature::Attribute);
  card.specialty = attribute >> 4U;
  card.level = attribute & 0x0FU;
  card.dpCost = s8(reader, creature::DpCost);
  card.dpBonus = s8(reader, creature::DpBonus);
  card.hp = s16(reader, creature::Hp);
  for (std::size_t i = 0; i < card.attacks.size(); ++i) {
    const std::size_t at = creature::Attacks + (i * AttackSize);
    card.attacks[i] = {.power = s16(reader, at),
                       .name = fixedText(reader, at + AttackNameOffset, NameSize)};
  }
  card.effect = program(reader, creature::Conditions, creature::Actions);
  card.crossEffect = s8(reader, creature::CrossEffect);
  card.supportIcon = s8(reader, creature::SupportIcon);
  card.text = textLines(reader, creature::Text);
  expectZero(reader, creature::Unknown1D, 1, context);
  expectZero(reader, creature::Unknown13B, 1, context);
  return card;
}

Card readOption(const ByteReader& reader, const RecordContext& context) {
  Card card;
  card.id = context.id;
  card.kind = CardKind::Option;
  card.name = fixedText(reader, NameOffset, NameSize);
  card.rewardRank = *reader.u8(option::RewardRank);
  card.effect = program(reader, option::Conditions, option::Actions);
  card.supportIcon = s8(reader, option::SupportIcon);
  card.text = textLines(reader, option::Text);
  expectZero(reader, option::Unknown1A, 2, context);
  expectZero(reader, option::UnknownE1, 1, context);
  return card;
}

Card readEvolve(const ByteReader& reader, const RecordContext& context) {
  Card card;
  card.id = context.id;
  card.kind = CardKind::Evolve;
  card.name = fixedText(reader, NameOffset, NameSize);
  card.rewardRank = *reader.u8(evolve::RewardRank);
  card.evolveEffect = s8(reader, evolve::Effect);
  card.text = textLines(reader, evolve::Text);
  expectZero(reader, evolve::Unknown6F, 1, context);
  return card;
}

struct Section {
  std::size_t count;
  std::size_t recordSize;
  CardKind kind;
};

core::Result<void> checkMagic(const ByteReader& reader, std::string_view magic,
                              std::string_view what) {
  const auto read = reader.chars(0, magic.size());
  if (!read || *read != magic) {
    return core::fail(std::format("{} does not start with \"{}\"", what, magic));
  }
  return {};
}

} // namespace

std::string_view cardKindName(CardKind kind) {
  switch (kind) {
  case CardKind::Creature:
    return "creature";
  case CardKind::Option:
    return "option";
  case CardKind::Evolve:
    return "evolve";
  }
  return "creature";
}

core::Result<CardTable> readCardTable(std::span<const std::byte> bytes) {
  const ByteReader header{bytes};
  if (auto magic = checkMagic(header, CardTableMagic, "the card table"); !magic) {
    return std::unexpected{magic.error()};
  }
  if (!header.contains(0, HeaderSize)) {
    return core::fail("the card table's header is cut short");
  }
  const std::array sections{
      Section{
          .count = *header.u16(4), .recordSize = CreatureRecordSize, .kind = CardKind::Creature},
      Section{.count = *header.u8(6), .recordSize = OptionRecordSize, .kind = CardKind::Option},
      Section{.count = *header.u8(7), .recordSize = EvolveRecordSize, .kind = CardKind::Evolve}};
  std::size_t expected = HeaderSize;
  for (const Section& section : sections) {
    expected += section.count * section.recordSize;
  }
  if (bytes.size() != expected) {
    return core::fail(
        std::format("the card table has {} bytes; its counts need {}", bytes.size(), expected));
  }
  CardTable table;
  std::size_t offset = HeaderSize;
  for (const Section& section : sections) {
    for (std::size_t i = 0; i < section.count; ++i, offset += section.recordSize) {
      const ByteReader record{bytes.subspan(offset, section.recordSize)};
      const RecordContext context{.id = static_cast<std::uint16_t>(table.cards.size()),
                                  .warnings = table.warnings};
      switch (section.kind) {
      case CardKind::Creature:
        table.cards.push_back(readCreature(record, context));
        break;
      case CardKind::Option:
        table.cards.push_back(readOption(record, context));
        break;
      case CardKind::Evolve:
        table.cards.push_back(readEvolve(record, context));
        break;
      }
    }
  }
  return table;
}

core::Result<DeckTable> readDeckTable(std::span<const std::byte> bytes, std::size_t cardCount) {
  const ByteReader reader{bytes};
  if (auto magic = checkMagic(reader, DeckTableMagic, "the deck table"); !magic) {
    return std::unexpected{magic.error()};
  }
  if (!reader.contains(0, HeaderSize)) {
    return core::fail("the deck table's header is cut short");
  }
  const std::size_t count = *reader.u8(4);
  if (bytes.size() != HeaderSize + (count * DeckRecordSize)) {
    return core::fail(std::format("the deck table has {} bytes; {} decks need {}", bytes.size(),
                                  count, HeaderSize + (count * DeckRecordSize)));
  }
  DeckTable table;
  for (std::size_t i = 0; i < count; ++i) {
    const ByteReader record{bytes.subspan(HeaderSize + (i * DeckRecordSize), DeckRecordSize)};
    Deck read;
    read.index = static_cast<std::uint16_t>(i);
    for (std::size_t slot = 0; slot < read.cards.size(); ++slot) {
      read.cards[slot] = *record.u16(slot * 2);
      if (read.cards[slot] >= cardCount) {
        table.warnings.push_back(std::format("deck {}: slot {} names card {}, past the {} cards", i,
                                             slot, read.cards[slot], cardCount));
      }
    }
    read.name = fixedText(record, deck::Name, deck::NameSize);
    read.owner = fixedText(record, deck::Owner, deck::OwnerSize);
    for (std::size_t style = 0; style < read.cpuStyle.size(); ++style) {
      read.cpuStyle[style] = *record.u8(deck::CpuStyle + style);
    }
    read.stage = *record.u8(deck::Stage);
    read.stageArg = *record.u8(deck::StageArg);
    read.prizePack = *record.u8(deck::PrizePack);
    read.partnerArmor = *record.u8(deck::PartnerArmor);
    table.decks.push_back(std::move(read));
  }
  return table;
}

std::string taggedText(std::string_view raw) {
  std::string text;
  for (std::size_t i = 0; i < raw.size(); ++i) {
    const char c = raw[i];
    if (c == '*' && i + 2 < raw.size()) {
      std::string_view tag;
      switch (raw[i + 1]) {
      case 'a':
        tag = "specialty";
        break;
      case 'b':
        tag = "attack";
        break;
      case 'c':
        tag = "color";
        break;
      case 'd':
        tag = "icon";
        break;
      case 'e':
        tag = "level";
        break;
      default:
        break;
      }
      const char argument = raw[i + 2];
      if (!tag.empty() && argument > ' ' && argument < 0x7F && argument != '{' && argument != '}') {
        text += std::format("{{{}:{}}}", tag, argument);
        i += 2;
        continue;
      }
    }
    if (c == '{' || c == '}') {
      text.append(2, c);
    } else if (c >= ' ' && c < 0x7F) {
      text.push_back(c);
    } else {
      text += std::format("{{byte:{:02x}}}", static_cast<unsigned>(static_cast<unsigned char>(c)));
    }
  }
  return text;
}

} // namespace dwe::formats::duel
