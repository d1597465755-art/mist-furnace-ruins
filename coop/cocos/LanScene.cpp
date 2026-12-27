#include "LanScene.hpp"
#include "../../Classes/SharpLabel.hpp"
#include "../../Classes/CombatEffects.hpp"

#include "2d/CCDrawNode.h"
#include "2d/CCLabel.h"
#include "base/CCDirector.h"
#include "ui/UIButton.h"
#include "ui/UIEditBox/UIEditBox.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace coop {
namespace {

using namespace cocos2d;
constexpr float kWidth = 1000;
constexpr float kHeight = 680;
constexpr float kButtonHeight = 42;
constexpr std::size_t kPageSize = 4;
#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC
constexpr const char* kFont = "PingFang SC";
#elif CC_TARGET_PLATFORM == CC_PLATFORM_WIN32
constexpr const char* kFont = "Microsoft YaHei";
#else
constexpr const char* kFont = "Noto Sans CJK SC";
#endif
const Color4F kBackground(0.06f, 0.085f, 0.11f, 1.0f);
const Color4F kPanel(0.105f, 0.15f, 0.19f, 1.0f);
const Color4F kButton(0.19f, 0.25f, 0.29f, 1.0f);
const Color4F kAccent(0.12f, 0.35f, 0.32f, 1.0f);
const Color3B kSubtle(178, 196, 206);
const Color3B kAmber(249, 204, 126);

std::string vitals(const Vitals& stats) {
    return "生命 " + std::to_string(stats.hp) + "/" + std::to_string(stats.maxHp) +
        "    护盾 " + std::to_string(stats.block) + "    中毒 " + std::to_string(stats.poison);
}

}  // namespace

LanScene::LanScene(BattleFactory factory, std::function<void()> back)
    : session_(std::move(factory)), back_(std::move(back)) {}

LanScene* LanScene::create(BattleFactory factory, std::function<void()> back) {
    auto* scene = new LanScene(std::move(factory), std::move(back));
    if (!scene->init()) {
        delete scene;
        return nullptr;
    }
    scene->autorelease();
    scene->content_ = cocos2d::Node::create();
    scene->addChild(scene->content_);
    scene->effects_ = cocos2d::Node::create();
    scene->addChild(scene->effects_, 2);
    scene->rebuild();
    scene->scheduleUpdate();
    return scene;
}

void LanScene::update(float) {
    session_.poll();
    if (needsDraw_ || drawnChange_ != session_.changeCount()) {
        rebuild();
    }
}

void LanScene::panel(float x, float y, float width, float height, const Color4F& color) {
    auto* shape = DrawNode::create();
    shape->drawSolidRect(Vec2(x, y), Vec2(x + width, y + height), color);
    content_->addChild(shape);
}

void LanScene::text(const std::string& value, float x, float y, float width, float height,
                    float size, const Color3B& color) {
    auto* label = createSharpLabel(value, kFont, size, Size(width, height),
                                   TextHAlignment::LEFT, TextVAlignment::CENTER);
    label->setOverflow(Label::Overflow::SHRINK);
    label->setAnchorPoint(Vec2::ANCHOR_BOTTOM_LEFT);
    label->setPosition(x, y);
    label->setTextColor(Color4B(color.r, color.g, color.b, 255));
    content_->addChild(label);
}

void LanScene::button(const std::string& title, float x, float y, float width,
                       std::function<void()> action, bool enabled, bool emphasis) {
    panel(x, y, width, kButtonHeight, enabled ? (emphasis ? kAccent : kButton) : kPanel);
    auto* widget = ui::Button::create();
    widget->ignoreContentAdaptWithSize(false);
    widget->setContentSize(Size(width, kButtonHeight));
    widget->setPosition(Vec2(x + width / 2, y + kButtonHeight / 2));
    auto* label = createSharpLabel(title, kFont, 17, Size(width, kButtonHeight),
                                   TextHAlignment::CENTER, TextVAlignment::CENTER);
    const auto color = enabled ? Color3B::WHITE : kSubtle;
    label->setTextColor(Color4B(color.r, color.g, color.b, 255));
    label->setPosition(width / 2, kButtonHeight / 2);
    widget->addChild(label);
    widget->setTouchEnabled(enabled);
    widget->addClickEventListener(
        [action = std::move(action)](Ref*) { action(); });
    content_->addChild(widget);
}

ui::EditBox* LanScene::field(const std::string& value, float x, float y, float width,
                             int maxLength, bool numeric) {
    panel(x, y, width, kButtonHeight, kPanel);
    auto* entry = ui::EditBox::create(Size(width, kButtonHeight), std::string{});
    entry->setPosition(Vec2(x + width / 2, y + kButtonHeight / 2));
    entry->setFont("Arial", 20);
    entry->setFontColor(Color3B::WHITE);
    entry->setMaxLength(maxLength);
    entry->setInputMode(numeric ? ui::EditBox::InputMode::NUMERIC
                                : ui::EditBox::InputMode::SINGLE_LINE);
    entry->setText(value.c_str());
    content_->addChild(entry);
    return entry;
}

void LanScene::rebuild() {
    if (ipField_ && portField_) {
        ipv4_ = ipField_->getText();
        port_ = portField_->getText();
    }
    content_->removeAllChildren();
    ipField_ = nullptr;
    portField_ = nullptr;
    needsDraw_ = false;
    drawnChange_ = session_.changeCount();

    auto* director = Director::getInstance();
    const auto size = director->getVisibleSize();
    const float scale = std::min(size.width / kWidth, size.height / kHeight);
    content_->setScale(scale);
    content_->setPosition(director->getVisibleOrigin() +
        Vec2((size.width - kWidth * scale) / 2, (size.height - kHeight * scale) / 2));
    effects_->setScale(scale);
    effects_->setPosition(content_->getPosition());
    if (!session_.snapshot().battle) {
        effects_->removeAllChildren();
        previousBattle_.reset();
    }
    panel(0, 0, kWidth, kHeight, kBackground);
    text("余烬行者 · 局域网合作", 40, 615, 680, 48, 38);

    if (session_.connection() != Connection::Offline) {
        button("离开房间", 804, 620, 156, [this] {
            session_.leave();
            formError_.clear();
        });
    } else if (back_) {
        button("返回", 804, 620, 156, [this] { back_(); });
    }
    const auto& notice = formError_.empty() ? session_.notice() : formError_;
    if (!notice.empty()) {
        text(notice, 40, 575, 920, 34, 17, kAmber);
    }

    if (session_.connection() == Connection::Joining) {
        text("正在等待房主响应。", 40, 486, 920, 42, 22, kSubtle);
    } else if (session_.snapshot().battle) {
        combat();
        combatFeedback();
    } else if (session_.connection() == Connection::Offline) {
        connectionForm();
    } else {
        lobby();
    }
}

void LanScene::connectionForm() {
    text("房主的 IPv4 地址", 40, 500, 370, 38, 18, kSubtle);
    text("TCP 端口", 430, 500, 170, 38, 18, kSubtle);
    ipField_ = field(ipv4_, 40, 454, 360, 15, false);
    portField_ = field(port_, 430, 454, 170, 5, true);
    button("加入房间", 40, 384, 170, [this] { openRoom(false); });
    button("创建房间", 230, 384, 170, [this] { openRoom(true); }, true, true);
    text("两台电脑连到同一局域网后，客机填写房主的局域网 IPv4 地址。",
         40, 327, 920, 38, 17, kSubtle);
}

void LanScene::openRoom(bool host) {
    ipv4_ = ipField_->getText();
    port_ = portField_->getText();
    unsigned int number = 0;
    const auto* last = port_.data() + port_.size();
    const auto parsed = std::from_chars(port_.data(), last, number);
    if (parsed.ec != std::errc{} || parsed.ptr != last || number == 0 || number > 65535) {
        formError_ = "请输入 1 至 65535 之间的 TCP 端口。";
        needsDraw_ = true;
        return;
    }
    formError_.clear();
    const auto port = static_cast<std::uint16_t>(number);
    if (host) {
        session_.createRoom(port);
    } else {
        session_.joinRoom(ipv4_, port);
    }
    needsDraw_ = true;
}

void LanScene::lobby() {
    const auto& state = session_.snapshot();
    const auto local = session_.localSlot();
    const bool hosting = local == Slot::Host;
    const std::string title = hosting
        ? "房间监听端口 " + std::to_string(session_.listeningPort()) : "已加入房间";
    text(title, 40, 533, 920, 38, 22);
    for (std::size_t i = 0; i < state.seats.size(); ++i) {
        const auto& seat = state.seats[i];
        const auto slot = static_cast<Slot>(i);
        const float x = 40 + 466 * static_cast<float>(i);
        panel(x, 428, 454, 94, kPanel);
        text(std::string(name(slot)) + (slot == local ? "（你）" : ""),
             x + 16, 477, 422, 34, 24);
        const auto detail = seat.occupied
            ? std::string(name(seat.hero)) + (seat.ready ? "  |  已准备" : "  |  未准备")
            : "等待玩家加入";
        text(detail, x + 16, 441, 422, 32, 18, kSubtle);
    }

    const auto& me = state.seats[static_cast<std::size_t>(local)];
    text("你的角色", 40, 372, 400, 34, 20);
    button(name(Hero::Sentinel), 40, 326, 174, [this] { session_.chooseHero(Hero::Sentinel); },
           true, me.hero == Hero::Sentinel);
    button(name(Hero::Alchemist), 226, 326, 174, [this] { session_.chooseHero(Hero::Alchemist); },
           true, me.hero == Hero::Alchemist);
    text(std::string("敌方编队  ") + name(state.enemy), 40, 262, 920, 34, 20);
    if (hosting) {
        for (int i = 0; i < 3; ++i) {
            const auto kind = static_cast<EnemyKind>(i);
            button(name(kind), 40 + 186.0f * i, 218, 174,
                   [this, kind] { session_.chooseEnemy(kind); }, true, state.enemy == kind);
        }
    }
    const bool ready = me.ready;
    button(ready ? "取消准备" : "准备", 40, 128, 174,
           [this, ready] { session_.setReady(!ready); }, true, !ready);
    if (hosting) {
        const bool canStart = state.seats[0].ready && state.seats[1].occupied && state.seats[1].ready;
        button("开始战斗", 226, 128, 174, [this] { session_.startBattle(); }, canStart, true);
    }
}

void LanScene::combatFeedback() {
    const auto& now = *session_.snapshot().battle;
    if (previousBattle_) {
        const auto& before = *previousBattle_;
        for (size_t i=0; i<now.players.size(); ++i) {
            int lost=before.players[i].stats.hp-now.players[i].stats.hp;
            if (lost>0) combatfx::show(effects_, {415.f+466.f*i,470},
                {lost>=10?ember::ImpactKind::Heavy:ember::ImpactKind::Hit,-1-int(i),lost},1,.72f);
        }
        for (const auto& foe : now.enemies) {
            const auto old=std::find_if(before.enemies.begin(),before.enemies.end(),
                [&](const EnemyView& other){return other.id==foe.id;});
            if (old==before.enemies.end()) continue;
            const auto& a=old->stats; const auto& b=foe.stats;
            // Round transitions clear old guard as part of upkeep.
            bool sameTurn=before.round==now.round && before.active==now.active;
            auto hit=ember::cardImpact(int(foe.id),a.hp,sameTurn?a.block:b.block,a.poison,b.hp,b.block,b.poison);
            if (!hit.damage && !hit.shield && !hit.poison) continue;
            if (!sameTurn && hit.damage && a.poison>0) hit.kind=ember::ImpactKind::Venom;
            // The detail panel can already have switched to the next living foe.
            // Name the recipient so the finishing blow stays identifiable.
            const auto i=static_cast<float>(old-before.enemies.begin());
            combatfx::show(effects_,{220.f+185.f*i,352},hit,1,.7f,foe.name+" ");
        }
    }
    previousBattle_=now;
}

void LanScene::combat() {
    const auto& state = session_.snapshot();
    const auto& view = *state.battle;
    const auto local = session_.localSlot();
    const bool ongoing = view.outcome == Outcome::Ongoing;
    const bool myTurn = ongoing && view.active == local && local != Slot::None;
    const auto headline = ongoing
        ? "第 " + std::to_string(view.round) + " 轮  |  " +
            (myTurn ? "轮到你行动" : std::string(name(view.active)) + "行动中")
        : (view.outcome == Outcome::Victory ? "战斗胜利" : "队伍战败");
    text(headline, 40, 533, 920, 42, 27, ongoing ? Color3B::WHITE : kAmber);

    for (std::size_t i = 0; i < view.players.size(); ++i) {
        const auto& player = view.players[i];
        const auto slot = static_cast<Slot>(i);
        const float x = 40 + 466 * static_cast<float>(i);
        panel(x, 441, 454, 83, slot == view.active ? kAccent : kPanel);
        text(std::string(name(slot)) + (slot == local ? "（你）  |  " : "  |  ") +
             name(state.seats[i].hero), x + 14, 489, 420, 27, 20);
        text(vitals(player.stats) + "    能量 " + std::to_string(player.energy),
             x + 14, 463, 420, 27, 16);
        text("手牌 " + std::to_string(player.handSize) + "    抽牌堆 " +
             std::to_string(player.drawSize) + "    弃牌堆 " + std::to_string(player.discardSize),
             x + 14, 441, 420, 24, 15, kSubtle);
    }

    const auto alive = [](const EnemyView& enemy) { return enemy.stats.hp > 0; };
    auto selected = std::find_if(view.enemies.begin(), view.enemies.end(), [this, &alive, ongoing](
            const EnemyView& enemy) { return enemy.id == target_ && (!ongoing || alive(enemy)); });
    if (selected == view.enemies.end()) {
        selected = std::find_if(view.enemies.begin(), view.enemies.end(), alive);
    }
    if (selected == view.enemies.end() && !view.enemies.empty()) {
        selected = view.enemies.begin();
    }
    if (selected != view.enemies.end()) {
        target_ = selected->id;
        panel(40, 341, 920, 88, kPanel);
        text("目标 " + std::to_string(selected->id) + " · " + selected->name + "  |  " +
             vitals(selected->stats), 54, 398, 730, 27, 20);
        text("敌人意图  " + describeIntent(selected->intent), 54, 371, 730, 27, 20, kAmber);
        if (!selected->intent.hint.empty()) {
            text(selected->intent.hint, 54, 345, 730, 26, 16, kSubtle);
        }
        std::vector<std::uint32_t> living;
        for (const auto& enemy : view.enemies) {
            if (alive(enemy)) {
                living.push_back(enemy.id);
            }
        }
        if (living.size() > 1) {
            auto next = std::find(living.begin(), living.end(), target_);
            if (next != living.end()) {
                ++next;
            }
            const auto nextId = next != living.end() ? *next : living.front();
            button("切换目标", 804, 364, 140, [this, nextId] {
                target_ = nextId;
                needsDraw_ = true;
            });
        }
    } else {
        target_ = 0;
    }

    const auto pages = std::max<std::size_t>(1, (view.hand.size() + kPageSize - 1) / kPageSize);
    page_ = std::min(page_, pages - 1);
    text(view.hand.empty() ? "当前没有手牌" : "你的手牌", 40, 302, 330, 36, 20);
    if (pages > 1) {
        button("切换手牌页", 770, 294, 190, [this, pages] {
            page_ = (page_ + 1) % pages;
            needsDraw_ = true;
        });
    }
    const auto me = local == Slot::Guest ? 1u : 0u;
    for (std::size_t i = 0; i < kPageSize && page_ * kPageSize + i < view.hand.size(); ++i) {
        const auto& card = view.hand[page_ * kPageSize + i];
        const float x = 40 + 233 * static_cast<float>(i);
        panel(x, 155, 221, 137, kPanel);
        text(card.name, x + 12, 258, 196, 29, 19);
        text(card.description, x + 12, 205, 196, 51, 16, kSubtle);
        const auto target = card.targetsEnemy ? target_ : 0;
        const bool playable = myTurn && view.players[me].energy >= card.cost &&
            (!card.targetsEnemy || target != 0);
        button("出牌  |  " + std::to_string(card.cost) + " 能量", x + 10, 160, 201,
               [this, revision = state.revision, id = card.id, target] {
                   session_.playCard(revision, id, target);
               }, playable, true);
    }

    text("战斗日志", 40, 118, 410, 29, 18);
    const auto start = view.log.size() > 4 ? view.log.size() - 4 : 0;
    for (std::size_t i = start; i < view.log.size(); ++i) {
        text(view.log[i], 40, 94 - 25.0f * static_cast<float>(i - start), 691, 26, 17, kSubtle);
    }
    if (ongoing) {
        button("结束回合", 770, 47, 190, [this, revision = state.revision] {
            session_.endTurn(revision);
        }, myTurn, true);
    } else if (local == Slot::Host) {
        button("返回房间", 770, 47, 190, [this] { session_.returnToLobby(); }, true, true);
    } else if (local == Slot::None) {
        button("回到连接界面", 770, 47, 190, [this] { session_.leave(); }, true, true);
    }
}

}  // namespace coop
