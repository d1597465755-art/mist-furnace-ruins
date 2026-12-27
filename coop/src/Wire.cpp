#include "Wire.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace coop::wire {
namespace {

// Version 2 adds a UTF-8 enemy intent hint to each battle snapshot.
constexpr std::uint8_t kVersion = 2;
constexpr std::size_t kMaxText = 1024;
constexpr std::size_t kMaxCards = 32;
constexpr std::size_t kMaxEnemies = 16;
constexpr std::size_t kMaxLogLines = 48;

enum class Tag : std::uint8_t { Hello, Hero, Ready, Play, End, Snapshot, Notice };

class Writer {
public:
    void byte(std::uint8_t value) { data_.push_back(static_cast<char>(value)); }

    template <typename Enum>
    void enumerator(Enum value) { byte(static_cast<std::uint8_t>(value)); }

    void number(std::uint32_t value) {
        for (int shift = 24; shift >= 0; shift -= 8) {
            byte(static_cast<std::uint8_t>(value >> shift));
        }
    }

    void integer(int value) {
        if (value < 0) {
            throw std::runtime_error("Negative value in battle snapshot");
        }
        number(static_cast<std::uint32_t>(value));
    }

    void count(std::size_t value, std::size_t limit) {
        if (value > limit) {
            throw std::runtime_error("Snapshot field exceeds its size limit");
        }
        number(static_cast<std::uint32_t>(value));
    }

    void text(const std::string& value) {
        count(value.size(), kMaxText);
        data_.append(value);
    }

    std::string finish() && {
        if (data_.size() > kMaxPayload) {
            throw std::runtime_error("Message exceeds maximum payload");
        }
        return std::move(data_);
    }

private:
    std::string data_;
};

class Reader {
public:
    explicit Reader(std::string_view data) : data_(data) {}

    std::uint8_t byte() { return static_cast<std::uint8_t>(take(1).front()); }

    bool flag() {
        const auto value = byte();
        if (value > 1) {
            throw std::runtime_error("Invalid flag in room message");
        }
        return value == 1;
    }

    template <typename Enum>
    Enum enumerator(Enum lastValue) {
        const auto value = byte();
        if (value > static_cast<std::uint8_t>(lastValue)) {
            throw std::runtime_error("Invalid enum value in room message");
        }
        return static_cast<Enum>(value);
    }

    std::uint32_t number() {
        std::uint32_t value = 0;
        for (unsigned char digit : take(4)) {
            value = (value << 8) | digit;
        }
        return value;
    }

    int integer() {
        const auto value = number();
        if (value > static_cast<std::uint32_t>(std::numeric_limits<int>::max())) {
            throw std::runtime_error("Battle stat exceeds integer range");
        }
        return static_cast<int>(value);
    }

    std::size_t count(std::size_t limit) {
        const auto value = number();
        if (value > limit) {
            throw std::runtime_error("Message field exceeds its size limit");
        }
        return value;
    }

    std::string text() { return std::string(take(count(kMaxText))); }

    void finish() const {
        if (!data_.empty()) {
            throw std::runtime_error("Extra bytes in room message");
        }
    }

private:
    std::string_view take(std::size_t count) {
        if (count > data_.size()) {
            throw std::runtime_error("Incomplete room message");
        }
        const auto bytes = data_.substr(0, count);
        data_.remove_prefix(count);
        return bytes;
    }

    std::string_view data_;
};

void writeVitals(Writer& writer, const Vitals& stats) {
    writer.integer(stats.hp);
    writer.integer(stats.maxHp);
    writer.integer(stats.block);
    writer.integer(stats.poison);
}

Vitals readVitals(Reader& reader) {
    return {reader.integer(), reader.integer(), reader.integer(), reader.integer()};
}

void writeEnemy(Writer& writer, const EnemyView& enemy) {
    writer.number(enemy.id);
    writer.text(enemy.name);
    writeVitals(writer, enemy.stats);
    writer.enumerator(enemy.intent.kind);
    writer.integer(enemy.intent.amount);
    for (bool target : enemy.intent.targets) {
        writer.byte(target);
    }
    writer.integer(enemy.intent.poisonOnHit);
    writer.text(enemy.intent.hint);
}

EnemyView readEnemy(Reader& reader) {
    EnemyView enemy;
    enemy.id = reader.number();
    enemy.name = reader.text();
    enemy.stats = readVitals(reader);
    enemy.intent.kind = reader.enumerator(IntentKind::Purge);
    enemy.intent.amount = reader.integer();
    for (bool& target : enemy.intent.targets) {
        target = reader.flag();
    }
    enemy.intent.poisonOnHit = reader.integer();
    enemy.intent.hint = reader.text();
    return enemy;
}

void writeCard(Writer& writer, const CardView& card) {
    writer.number(card.id);
    writer.text(card.name);
    writer.text(card.description);
    writer.integer(card.cost);
    writer.byte(card.targetsEnemy);
}

CardView readCard(Reader& reader) {
    return {reader.number(), reader.text(), reader.text(), reader.integer(), reader.flag()};
}

template <typename Item>
void writeList(Writer& writer, const std::vector<Item>& items, std::size_t limit,
               void (*writeItem)(Writer&, const Item&)) {
    writer.count(items.size(), limit);
    for (const auto& item : items) {
        writeItem(writer, item);
    }
}

template <typename Item>
std::vector<Item> readList(Reader& reader, std::size_t limit, Item (*readItem)(Reader&)) {
    const auto count = reader.count(limit);
    std::vector<Item> items;
    items.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        items.push_back(readItem(reader));
    }
    return items;
}

void writeBattle(Writer& writer, const BattleView& view) {
    writer.integer(view.round);
    writer.enumerator(view.active);
    writer.enumerator(view.outcome);
    for (const auto& player : view.players) {
        writeVitals(writer, player.stats);
        writer.integer(player.energy);
        writer.integer(player.handSize);
        writer.integer(player.drawSize);
        writer.integer(player.discardSize);
    }
    writeList(writer, view.enemies, kMaxEnemies, writeEnemy);
    writeList(writer, view.hand, kMaxCards, writeCard);
    writeList<std::string>(writer, view.log, kMaxLogLines,
        [](Writer& out, const std::string& line) { out.text(line); });
}

BattleView readBattle(Reader& reader) {
    BattleView view;
    view.round = reader.integer();
    view.active = reader.enumerator(Slot::None);
    view.outcome = reader.enumerator(Outcome::Defeat);
    for (auto& player : view.players) {
        player = {readVitals(reader), reader.integer(), reader.integer(),
                  reader.integer(), reader.integer()};
    }
    view.enemies = readList(reader, kMaxEnemies, readEnemy);
    view.hand = readList(reader, kMaxCards, readCard);
    view.log = readList<std::string>(reader, kMaxLogLines,
        [](Reader& in) { return in.text(); });
    return view;
}

void write(Writer& writer, const Hello&) {
    writer.enumerator(Tag::Hello);
}

void write(Writer& writer, const ChooseHero& selection) {
    writer.enumerator(Tag::Hero);
    writer.enumerator(selection.hero);
}

void write(Writer& writer, const Ready& ready) {
    writer.enumerator(Tag::Ready);
    writer.byte(ready.ready);
}

void write(Writer& writer, const Move& move) {
    if (const auto* card = std::get_if<PlayCard>(&move.action)) {
        writer.enumerator(Tag::Play);
        writer.number(move.revision);
        writer.number(card->cardId);
        writer.number(card->targetId);
    } else {
        writer.enumerator(Tag::End);
        writer.number(move.revision);
    }
}

void write(Writer& writer, const Snapshot& snapshot) {
    writer.enumerator(Tag::Snapshot);
    writer.number(snapshot.revision);
    writer.enumerator(snapshot.phase);
    writer.enumerator(snapshot.enemy);
    for (const auto& seat : snapshot.seats) {
        writer.byte(seat.occupied);
        writer.byte(seat.ready);
        writer.enumerator(seat.hero);
    }
    if (snapshot.battle) {
        writeBattle(writer, *snapshot.battle);
    }
}

void write(Writer& writer, const Notice& notice) {
    writer.enumerator(Tag::Notice);
    writer.text(notice.text);
}

Snapshot readSnapshot(Reader& reader) {
    Snapshot snapshot;
    snapshot.revision = reader.number();
    snapshot.phase = reader.enumerator(Phase::Finished);
    snapshot.enemy = reader.enumerator(EnemyKind::FurnaceHeart);
    for (auto& seat : snapshot.seats) {
        seat = {reader.flag(), reader.flag(), reader.enumerator(Hero::Alchemist)};
    }
    if (snapshot.phase != Phase::Lobby) {
        snapshot.battle = readBattle(reader);
    }
    return snapshot;
}

Message readMessage(Reader& reader) {
    switch (reader.enumerator(Tag::Notice)) {
        case Tag::Hello: return Hello{};
        case Tag::Hero: return ChooseHero{reader.enumerator(Hero::Alchemist)};
        case Tag::Ready: return Ready{reader.flag()};
        case Tag::Play: return Move{reader.number(), PlayCard{reader.number(), reader.number()}};
        case Tag::End: return Move{reader.number(), EndTurn{}};
        case Tag::Snapshot: return readSnapshot(reader);
        case Tag::Notice: return Notice{reader.text()};
    }
    throw std::runtime_error("Unknown message type");
}

}  // namespace

std::string encode(const Message& message) {
    Writer writer;
    writer.byte(kVersion);
    std::visit([&writer](const auto& data) { write(writer, data); }, message);
    return std::move(writer).finish();
}

Message decode(std::string_view payload) {
    if (payload.size() > kMaxPayload) {
        throw std::runtime_error("Message exceeds maximum payload");
    }
    Reader reader(payload);
    if (reader.byte() != kVersion) {
        throw std::runtime_error("Incompatible room protocol version");
    }
    auto message = readMessage(reader);
    reader.finish();
    return message;
}

}  // namespace coop::wire
