#pragma once
#include "Game.hpp"
#include "Records.hpp"
#include "lan/Room.hpp"
#include "Theme.hpp"
#include "Sound.hpp"
#include "Impact.hpp"
#include "RouteMap.hpp"
#include <cmath>
#include <ctime>

namespace ember {
inline constexpr int kOpenLan = 130;
constexpr int WIDTH = 1280, HEIGHT = 800;
struct Box {
    int x, y, w, h;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
enum class Shape { Rect, Ellipse, Line, Poly, Text, Image, Push, Pop };
struct Mark {
    Shape shape;
    Box box;
    uint32_t color;
    std::string text;
    int size = 16;
    std::vector<std::array<int, 2>> points;
    std::array<int, 4> crop{{0, 0, 10000, 10000}};
    bool cover = true;
    int opacity = 255;
    int actor = -2;
};
struct Button {
    Box box;
    int command, value;
    bool enabled;
};
constexpr uint32_t BG = 0x10252A, PANEL = 0x182F32, INK = 0xECE9D8, MUTED = 0xA8B7AC, GOLD = 0xD8B777,
                   LINE = 0x38504E, TEAL = 0x74A796, RED = 0xD88D79, PAPER = 0xE4E1CC;
struct View {
    lan::Room room;
    int hitSeat = -1;
    void lobby(const Game &);
    static Box partyBox(int seat, int role);
    void partyActors(const State &);
    void partyBanner(const State &);
    std::vector<Mark> marks;
    std::vector<Button> buttons;
    struct Pose {
        int index;
        float x, y, angle, scale;
    };
    std::vector<Pose> poses;
    int hovered = -1, dragged = -1, pointerX = 0, pointerY = 0, sceneIndex = 0, unitTooltip = -2,
        deckPage = 0;
    bool enlargeCards = true, quickAnimations = false;
    std::vector<std::string> history;
    // Tight alpha bounds measured from the atlas; the anchor is the visible feet, not cell bottom.
    static std::array<int, 4> actorCrop(int sprite) {
        static const int bounds[6][4] = {{21, 47, 479, 442}, {14, 37, 470, 453}, {20, 86, 478, 377},
                                         {11, 18, 482, 453}, {27, 13, 455, 461}, {84, 64, 336, 390}};
        auto b = bounds[std::clamp(sprite, 0, 5)];
        return {{(sprite % 2) * 5000 + b[0] * 10000 / 1024, (sprite / 2) * 3333 + b[1] * 10000 / 1536,
                 b[2] * 10000 / 1024, b[3] * 10000 / 1536}};
    }
    static Box groundedBox(int x, int feet, int height, int sprite) {
        auto c = actorCrop(sprite);
        float aspect = (c[2] * 1024.f) / (c[3] * 1536.f);
        int width = int(height * aspect + .5f);
        return {x - width / 2, feet - height, width, height};
    }
    static Box heroBox(int role = 0) { return groundedBox(260, 506, 208, role); }
    static Box foeBox(int index, int count, int kind = 0) {
        int x = count == 1 ? 1010 : count == 2 ? 830 + index * 240 : 690 + index * 205;
        int sprite = kind == 0 ? 2 : kind == 1 ? 3 : 4;
        int height = kind == 0 ? 155 : kind == 1 ? 186 : 204;
        if (count >= 3)
            height = int(height * .94f);
        return groundedBox(x, 494, height, sprite);
    }
    static Pose heldPose(int x, int y) {
        return {-1, float(std::clamp(x, 100, 1180)), float(std::clamp(y, 128, 672)), 0, 1};
    }
    void actorSprite(Box box, int sprite) { image(box, "characters.png", actorCrop(sprite)); }
    void contactShadow(Box box) {
        int width = int(box.w * .70f);
        ellipse(box.x + (box.w - width) / 2, box.y + box.h - 5, width, 9, 0x35403A);
    }
    static Box unitHitBox(Box b) { return {b.x, b.y - 84, b.w, b.h + 84}; }
    bool choosingRole = false, locked = false, hideHand = false;
    // Pending projectiles affect only the HUD. Legal targets always use actual HP.
    std::vector<Impact> inFlight;
    float drawProgress = 1, enemyOffset = 0, heroOffset = 0;
    std::string actionTitle, actionDetail;
    bool inCard = false;
    int themeIndex = -1;
    bool soundEnabled = true, audioAvailable = true;
    int soundVolume = 60;
    const Theme &theme() const { return themeFor(themeIndex < 0 ? sceneIndex : themeIndex); }
    static int sceneFor(const State &s) {return World::nodes()[currentNode(s)].theme;}
    static const char *sceneName(int i) {return World::nodes().at(i).name;}
    void image(Box box, const std::string &asset, std::array<int, 4> crop = {{0, 0, 10000, 10000}},
               bool cover = true) {
        Mark m{Shape::Image, box, 0, asset};
        m.crop = crop;
        m.cover = cover;
        marks.push_back(m);
    }
    void push(float x, float y, float angle = 0, float scale = 1, int opacity = 255) {
        Mark m{Shape::Push, {int(x), int(y), int(scale * 1000), int(angle * 1000)}, 0, {}};
        m.opacity = opacity;
        marks.push_back(m);
    }
    void pop() { marks.push_back({Shape::Pop, {}, 0, {}}); }
    static Pose basePose(int index, int count) {
        float d = float(index) - (count - 1) * .5f;
        float gap = count <= 5 ? 125.f : std::min(108.f, 840.f / std::max(1, count - 1));
        return {index, 640 + d * gap, 692 + std::min(25.f, d * d * 4),
                d * std::min(5.f, 28.f / std::max(1, count - 1)), .94f};
    }
    static bool inside(const Pose &p, float x, float y) {
        float a = -p.angle * 3.14159265f / 180;
        float dx = x - p.x, dy = y - p.y;
        float xx = (std::cos(a) * dx - std::sin(a) * dy) / p.scale,
              yy = (std::sin(a) * dx + std::cos(a) * dy) / p.scale;
        return std::abs(xx) <= 87 && std::abs(yy) <= 113;
    }
    int handHit(int x, int y) const {
        for (auto it = poses.rbegin(); it != poses.rend(); ++it)
            if (inside(*it, float(x), float(y)))
                return it->index;
        for (auto it = poses.rbegin(); it != poses.rend(); ++it)
            if (inside(basePose(it->index, int(poses.size())), float(x), float(y)))
                return it->index;
        return -1;
    }
    void sprite(Box box, int index) {
        image(box, "characters.png", {{(index % 2) * 5000, (index / 2) * 3333, 5000, 3333}});
    }

    void rawRect(int x, int y, int w, int h, uint32_t col) {
        marks.push_back({Shape::Rect, {x, y, w, h}, col, {}});
    }
    void ellipse(int x, int y, int w, int h, uint32_t col) {
        marks.push_back({Shape::Ellipse, {x, y, w, h}, col, {}});
    }
    void line(int x, int y, int x2, int y2, uint32_t col) {
        marks.push_back({Shape::Line, {x, y, x2 - x, y2 - y}, col == LINE ? theme().edge : col, {}});
    }
    void poly(std::vector<std::array<int, 2>> points, uint32_t col) {
        Mark m{Shape::Poly, {}, col, {}};
        m.points = std::move(points);
        marks.push_back(std::move(m));
    }
    void bevel(Box b, uint32_t col, int cut) {
        int c = std::max(1, std::min({cut, b.w / 3, b.h / 3}));
        poly({{b.x + c, b.y},
              {b.x + b.w - c, b.y},
              {b.x + b.w, b.y + c},
              {b.x + b.w, b.y + b.h - c},
              {b.x + b.w - c, b.y + b.h},
              {b.x + c, b.y + b.h},
              {b.x, b.y + b.h - c},
              {b.x, b.y + c}},
             col);
    }
    void leaf(int x, int y, int direction, uint32_t col) {
        poly({{x, y + 7},
              {x + direction * 4, y},
              {x + direction * 13, y - 2},
              {x + direction * 12, y + 6},
              {x + direction * 5, y + 11}},
             col);
        line(x, y + 7, x + direction * 11, y + 1, blend(col, theme().frame, 28));
    }
    void panel(Box b, bool button = false, bool primary = false, bool enabled = true) {
        const auto &t = theme();
        bool slim = b.h < 40;
        int cut = slim ? 4 : 8;
        uint32_t face =
            button ? (enabled ? (primary ? t.accent : t.button) : blend(t.button, t.paper, 40)) : t.paper;
        bevel({b.x + 2, b.y + 3, b.w, b.h}, blend(t.frame, 0x1F2923, 30), cut);
        bevel(b, t.frame, cut);
        bevel({b.x + 2, b.y + 2, b.w - 4, b.h - 4}, t.edge, cut - 1);
        bevel({b.x + 5, b.y + 5, b.w - 10, b.h - 10}, face, std::max(2, cut - 3));
        line(b.x + cut, b.y + 4, b.x + b.w - cut, b.y + 4, blend(t.edge, t.bright, 35));
        line(b.x + cut, b.y + b.h - 4, b.x + b.w - cut, b.y + b.h - 4, blend(t.frame, t.edge, 25));
        uint32_t texture = blend(face, button ? t.frame : t.fiber, button ? 18 : 28);
        if (t.material == 0 || t.material == 1 || t.material == 4) {
            for (int row = 0; row < 3; ++row) {
                int y = b.y + 10 + row * (std::max(1, b.h - 20) / 3);
                line(b.x + 9, y, b.x + std::max(12, b.w / 3), y + 1, texture);
                line(b.x + b.w * 2 / 3, y + 2, b.x + b.w - 10, y, texture);
            }
        }
        if (t.material == 2) {
            for (int x = b.x + 12; x < b.x + b.w - 10; x += 18) {
                line(x, b.y + 6, x + 4, b.y + 9, texture);
                line(x, b.y + b.h - 9, x + 4, b.y + b.h - 6, texture);
            }
        }
        if (t.material == 3) {
            for (int x = b.x + 19; x < b.x + b.w - 12; x += 56) {
                line(x, b.y + 6, x + 7, b.y + 6, texture);
                line(x + 7, b.y + 6, x + 9, b.y + 9, texture);
            }
        }
        if (t.material == 5) {
            line(b.x + 12, b.y + 7, b.x + b.w - 12, b.y + 7, blend(t.accent, face, 30));
        }
        if (!slim) {
            for (int x : {b.x + 7, b.x + b.w - 8}) {
                ellipse(x - 2, b.y + 7, 4, 4, t.frame);
                ellipse(x - 1, b.y + 7, 2, 2, t.bright);
                ellipse(x - 2, b.y + b.h - 11, 4, 4, t.frame);
            }
        }
        if (!button && b.w > 250 && b.h > 100) {
            if (t.material <= 1 || t.material == 4) {
                leaf(b.x + 10, b.y + 18, 1, t.button);
                leaf(b.x + b.w - 10, b.y + b.h - 18, -1, t.button);
            } else {
                int x = b.x + b.w - 19, y = b.y + 18;
                poly({{x, y - 6}, {x + 5, y}, {x, y + 6}, {x - 5, y}}, t.accent);
            }
        }
    }
    void rect(int x, int y, int w, int h, uint32_t col) {
        if (!inCard && (col == BG || col == PANEL)) {
            panel({x, y, w, h});
            return;
        }
        rawRect(x, y, w, h, col);
    }
    uint32_t ink(uint32_t col) const {
        if (inCard)
            return col;
        if (col == INK || col == BG)
            return theme().ink;
        if (col == MUTED)
            return theme().muted;
        if (col == GOLD)
            return blend(theme().frame, theme().button, 24);
        if (col == TEAL)
            return 0x4D7466;
        return col;
    }
    void text(int x, int y, int w, int h, const std::string &t, int size = 16, uint32_t col = INK) {
        marks.push_back({Shape::Text, {x, y, w, h}, ink(col), t, size});
    }
    void glyph(int command, int x, int y, int size, uint32_t col) {
        int z = std::max(10, size), cx = x + z / 2, cy = y + z / 2;
        if (command == 102) {
            poly({{x, y + 2},
                  {cx, y + 4},
                  {x + z, y + 2},
                  {x + z, y + z - 1},
                  {cx, y + z + 1},
                  {x, y + z - 1}},
                 col);
            line(cx, y + 4, cx, y + z, theme().button);
        } else if (command == 123 || command == 121 || command == 122) {
            for (int i = 0; i < 4; ++i) {
                float a = i * 3.14159f / 2;
                int px = cx + int(std::cos(a) * z * .42f), py = cy + int(std::sin(a) * z * .42f);
                ellipse(px - 2, py - 2, 5, 5, col);
            }
            ellipse(x + 2, y + 2, z - 3, z - 3, col);
            ellipse(cx - 2, cy - 2, 5, 5, theme().button);
        } else if (command == 103 || command == 120) {
            bevel({x + 1, y, z - 2, z + 2}, col, 2);
            for (int i = 0; i < 3; ++i)
                line(x + 4, y + 4 + i * 4, x + z - 3, y + 4 + i * 4, theme().button);
        } else if (command == int(Command::EndTurn) || command == 101 || command == 111) {
            line(x, y + z / 2, x + z - 4, y + z / 2, col);
            poly({{x + z - 6, y}, {x + z, y + z / 2}, {x + z - 6, y + z}}, col);
        } else if (command == 110) {
            line(x, y + z, x + z - 2, y + 2, col);
            poly({{x + z - 7, y + 1}, {x + z, y}, {x + z - 1, y + 7}}, col);
            line(x, y + z - 5, x + 5, y + z, col);
        } else {
            poly({{cx, y}, {x + z, cy}, {cx, y + z}, {x, cy}}, col);
            ellipse(cx - 2, cy - 2, 4, 4, theme().button);
        }
    }
    void button(Box r, const std::string &label, int cmd, int value = 0, bool enabled = true,
                bool primary = false) {
        bool highlighted = primary || (enabled && !locked && dragged < 0 && r.contains(pointerX, pointerY));
        panel(r, true, highlighted, enabled);
        uint32_t col = enabled ? (highlighted ? theme().ink : theme().bright)
                               : blend(theme().bright, theme().button, 38);
        glyph(cmd, r.x + 11, r.y + r.h / 2 - 7, 14, col);
        text(r.x + 34, r.y + std::max(6, (r.h - 22) / 2), r.w - 42, r.h - 10, label, 16, col);
        buttons.push_back({r, cmd, value, enabled});
    }
    void button(Box r, const std::string &label, Command cmd, int value = 0, bool enabled = true,
                bool primary = false) {
        button(r, label, int(cmd), value, enabled, primary);
    }
    void bar(int x, int y, int w, int hp, int maxHp, uint32_t color = GOLD) {
        const auto &t = theme();
        bevel({x - 1, y - 1, w + 2, 13}, t.frame, 4);
        bevel({x, y, w, 11}, blend(t.frame, t.paper, 36), 3);
        int fill = int((w - 2) * std::clamp(double(hp) / std::max(1, maxHp), 0.0, 1.0));
        if (fill > 0) {
            uint32_t body = color == RED ? 0xAC5147 : 0x6E9673;
            bevel({x + 1, y + 1, fill, 9}, body, 2);
            rawRect(x + 3, y + 2, std::max(0, fill - 4), 2, blend(body, 0xF7D5A0, 36));
        }
    }
    void hero(int x, int y, int role, int scale = 1) {
        sprite({x - 75 * scale + int(heroOffset), y - 147 * scale, 150 * scale, 150 * scale}, role);
    }
    void enemy(int x, int y, int kind, float scale = 1) {
        sprite({x - int(125 * scale) + int(enemyOffset), y - int(245 * scale), int(250 * scale),
                int(250 * scale)},
               kind == 0   ? 2
               : kind == 1 ? 3
                           : 4);
    }
    void forest(int x, int y, int w, int h) {
        image({x, y, w, h}, "scenes.png", {{(sceneIndex % 2) * 5000, (sceneIndex / 2) * 3333, 5000, 3333}});
    }
    void battleBackground() {
        // Keep the full wide composition. Stretch only the foreground ground plane downward.
        static const int horizon[] = {7400, 7800, 7600, 7300, 7800, 7600};
        int x = (sceneIndex % 2) * 5000 + 12, y = (sceneIndex / 2) * 3333 + 25, h = 3283,
            split = h * horizon[sceneIndex] / 10000;
        image({0, 0, 1280, 450}, "scenes.png", {{x, y, 4976, split}}, false);
        image({0, 450, 1280, 350}, "scenes.png", {{x, y + split, 4976, h - split}}, false);
    }
    static std::string effectText(const Card &c) { return database().at(c.id).description; }
    void card(Card c, Box r, int cmd, int value, bool enabled = true, bool selected = false) {
        inCard = true;
        static const char *extra[]={"feint","reserve","scout","turnslash","shatter","steadfast","sample","detonate","dualtincture"};
        bool isNew=c.id>=int(adventure::Card::Feint);
        std::string illustration=isNew?std::string("cards/")+extra[c.id-int(adventure::Card::Feint)]:"";
        if(isNew && cmd>=0){
            // Use the artist's complete layout for stationary cards.
            image(r,illustration+"-face.png");
        }else{
            // Hands use the independent high-resolution art and dynamic cost/selection states.
            auto q=quality(c.id);
            const char* badge=q==Quality::Boss?"cards/boss.png":q==Quality::Elite?"cards/elite.png":"cards/normal.png";
            unsigned accent=q==Quality::Boss?0x945122:q==Quality::Elite?0x863F30:0x345750;
            bevel({r.x+3,r.y+4,r.w,r.h},0x232820,8);
            bevel(r,selected?0xFBB04F:0x262C24,8);
            bevel({r.x+4,r.y+4,r.w-8,r.h-8},accent,7);
            bevel({r.x+6,r.y+6,r.w-12,r.h-12},0xFAEACA,6);
            int artHeight=r.h==226?84:103;
            rawRect(r.x+10,r.y+44,r.w-20,artHeight+2,0x3D3529);
            Box artBox{r.x+11,r.y+45,r.w-22,artHeight};
            if(isNew)image(artBox,illustration+".png");
            else{
                static const int artwork[] = {0,1,2,3,4,5,8,9,10,11,3,2,4,5,8,9,10};
                int a=artwork[c.id];
                image(artBox,"card-art.png",{{(a%3)*3333,(a/3)*2500,3333,2500}});
            }
            text(r.x+47,r.y+11,r.w-53,30,c.name(),18,0x292B20);
            bevel({r.x+8,r.y+7,33,33},accent,6);
            text(r.x+18,r.y+9,23,28,std::to_string(database()[c.id].cost),20,0xFFF1D8);
            text(r.x+14,r.y+48+artHeight,r.w-28,r.h-artHeight-80,effectText(c),r.h==226?12:15,0x392D23);
            int foot=r.y+r.h-34;
            line(r.x+12,foot,r.x+r.w-12,foot,0xC9A576);
            bool common=c.id==0 || c.id==1 || c.id==12 || (c.id>=17 && c.id<=19);
            bool alchemist=(c.id>=6 && c.id<=9) || (c.id>=14 && c.id<=16) || c.id>=23;
            text(r.x+15,foot+3,88,24,common?"公用":alchemist?"雾药师":"铸盾人",13,accent);
            image({r.x+r.w-66,foot+3,54,20},badge);
        }
        if(!enabled){
            bevel({r.x+11,r.y+49,r.w-22,25},0x672C25,4);
            text(r.x+24,r.y+51,r.w-32,24,cmd==int(Command::Buy)?"金币不足":"能量不足",14,0xFFF0D6);
        }
        if (cmd >= 0) {
            buttons.push_back({r, cmd, value, enabled});
        }
        inCard = false;
    }
    void fan(const Game &g) {
        poses.clear();
        if (hideHand)
            return;
        int n = int(g.s.hand.size());
        std::vector<int> order;
        for (int i = 0; i < n; ++i)
            if (i != hovered && i != dragged && i != g.s.selected)
                order.push_back(i);
        if (g.s.selected >= 0 && g.s.selected < n && g.s.selected != dragged && g.s.selected != hovered)
            order.push_back(g.s.selected);
        if (hovered >= 0 && hovered < n && hovered != dragged)
            order.push_back(hovered);
        for (int i : order) {
            auto p = basePose(i, n);
            if (drawProgress < 1) {
                float t = std::clamp(drawProgress * (1 + .15f * (n - 1)) - .15f * i, 0.f, 1.f);
                if (t <= 0)
                    continue;
                t = 1 - (1 - t) * (1 - t) * (1 - t);
                p.x = 90 + (p.x - 90) * t;
                p.y = 724 + (p.y - 724) * t;
                p.angle = -45 + (p.angle + 45) * t;
                p.scale = .55f + .45f * t;
            }
            if ((i == hovered && enlargeCards) || i == g.s.selected) {
                p.y = 658;
                p.angle = 0;
                p.scale = 1.04f;
            }
            poses.push_back(p);
            push(p.x, p.y, p.angle, p.scale);
            card(g.s.hand[i], {-87, -113, 174, 226}, -1, i, database()[g.s.hand[i].id].cost <= g.s.energy,
                 i == hovered || i == g.s.selected);
            pop();
        }
        if (dragged >= 0 && dragged < n) {
            auto held = heldPose(pointerX, pointerY);
            push(held.x, held.y, held.angle, held.scale, pointerY < 650 ? 145 : 235);
            card(g.s.hand[dragged], {-87, -113, 174, 226}, -1, dragged,
                 database()[g.s.hand[dragged].id].cost <= g.s.energy, true);
            pop();
        }
    }

    void centeredButton(int y, const std::string &label, int command, bool primary = false) {
        Box r{470, y, 340, 54};
        bool highlighted = primary || r.contains(pointerX, pointerY);
        panel(r, true, highlighted);
        uint32_t col = highlighted ? theme().ink : theme().bright;
        int chars = int(label.size() / 3), start = r.x + (r.w - chars * 22 - 28) / 2;
        glyph(command, start, r.y + 18, 18, col);
        text(start + 30, r.y + 12, r.w - 45, 36, label, 22, col);
        buttons.push_back({r, command, 0, true});
    }
    static std::string foeName(const State& s,int index){
        auto& node=World::nodes()[currentNode(s)];
        if(!index && (node.elite() || node.id==10))return node.name;
        return s.enemies.at(index).name();
    }
    void actorHud(Box b, const std::string &name, int hp, int maximum, int block, int poison,
                  const std::string &action = "") {
        int x = b.x + b.w / 2 - 93, y = b.y - 75;
        rect(x - 7, y - 4, 200, 72, BG);
        text(x, y, 185, 24, name, 16);
        text(x + 107, y + 2, 84, 23, std::to_string(hp) + "/" + std::to_string(maximum), 14, GOLD);
        bar(x, y + 29, 185, hp, maximum, RED);
        std::string status = action;
        if (block)
            status += (status.empty() ? "" : "  ") + std::string("护盾 ") + std::to_string(block);
        if (poison)
            status += (status.empty() ? "" : "  ") + std::string("中毒 ") + std::to_string(poison);
        if (!status.empty())
            text(x, y + 44, 190, 18, status, 13, action.empty() ? TEAL : GOLD);
    }
    void tooltip(const Game &g) {
        if (unitTooltip == -2)
            return;
        int height = unitTooltip < 0 ? 208 : 270;
        int x = std::clamp(pointerX + 20, 12, 866),
            y = std::clamp(pointerY - height - 18, 74, HEIGHT - height - 48);
        panel({x, y, 400, height});
        if (unitTooltip == -3) {
            auto hero = room.state.mate.role ? adventure::Hero::Alchemist : adventure::Hero::Sentinel;
            text(x + 18, y + 15, 360, 30, std::string(adventure::heroName(hero)) + " · 队友", 21, GOLD);
            text(x + 18, y + 58, 360, 136, adventure::heroTalent(hero), 17, INK);
        } else if (unitTooltip == -1) {
            text(x + 18, y + 15, 360, 30, g.roleName() + " · 天赋", 21, GOLD);
            text(x + 18, y + 58, 360, 136, g.passive() + "\n\n遗物效果可在牌组面板查看。", 17, INK);
        } else if (unitTooltip < int(g.s.enemies.size())) {
            auto e = g.s.enemies[unitTooltip];
            text(x + 18, y + 15, 360, 30, foeName(g.s,unitTooltip), 21, GOLD);
            std::string traits = e.kind == 0   ? "特性：成群行动、每轮扑击，背上生着岩屑般的硬毛。"
                                 : e.kind == 1 ? "特性：以石甲为盾；体内中毒达到5层时会准备驱散。"
                                               : "特性：炉火驱动的古代构装体，会架盾，并每三轮爆发重击。";
            const auto hint = g.intent(unitTooltip).hint;
            if (!hint.empty())
                traits = "当前意图：" + hint;
            std::string story = e.kind == 0
                                    ? "传闻：矿道废弃后，它们循着熔炉余温迁入林间，仍守着不再归来的矿工。"
                                : e.kind == 1 ? "往事：它曾是修道院的守门石像。钟声消失后，仍在月下缓慢巡逻。"
                                              : "往事：城里最后一盏灯熄灭后，炉心仍记得工匠留下的点火口令。";
            text(x + 18, y + 59, 362, 82, traits, 17, INK);
            line(x + 18, y + 147, x + 380, y + 147, LINE);
            text(x + 18, y + 164, 362, 89, story, 17, MUTED);
        }
    }
    #include "EndlessView.inl"
    void overlayView(const Game &g, int overlay) {
        if (!overlay)
            return;
        buttons.clear();
        panel({104, 74, 1072, 654});
        button({1030, 91, 118, 39}, "关闭", 105);
        if (overlay == 1) {
            text(140, 98, 800, 40, "牌组与遗物 · " + std::to_string(g.s.deck.size()) + "张", 25, GOLD);
            int pages = std::max(1, (int(g.s.deck.size()) + 14) / 15),
                page = std::clamp(deckPage, 0, pages - 1);
            text(782, 146, 130, 28, std::to_string(page + 1) + " / " + std::to_string(pages) + " 页", 16,
                 MUTED);
            button({907, 141, 112, 34}, "上一页", 128, 0, page > 0);
            button({1030, 141, 112, 34}, "下一页", 129, 0, page + 1 < pages);
            int start = page * 15, end = std::min(start + 15, int(g.s.deck.size()));
            for (int i = start; i < end; ++i) {
                int slot = i - start, x = 144 + (slot % 5) * 194, y = 185 + (slot / 5) * 104;
                text(x, y, 187, 26, g.s.deck[i].name(), 18);
                text(x, y + 29, 181, 66, effectText(g.s.deck[i]), 13, MUTED);
            }
            line(144, 511, 1134, 511, LINE);
            text(145,520,970,28,"已装备遗物  "+std::to_string(g.s.owned())+"     攻击 +"+std::to_string(g.s.power)+"    防御 +"+std::to_string(g.s.guard)+"    ·    悬停查看效果",17,GOLD);
            if(g.s.acquired.empty())text(146,567,870,35,"尚未获得遗物。击败敌人有机会发现遗物。",17,MUTED);
            int hover=-1;
            for(int k=0;k<int(g.s.acquired.size());++k){
                int id=g.s.acquired[k],x=148+k%5*195,y=558+k/5*44;
                medallion(x+18,y+17,17,id);
                text(x+45,y+4,142,33,adventure::relicName(adventure::Relic(id)),17);
                if(Box{x,y,190,40}.contains(pointerX,pointerY))hover=id;
            }
            if(hover>=0)text(146,661,920,40,adventure::relicDescription(adventure::Relic(hover)),17,GOLD);
        }
        if(overlay==7)removeCards(g.s);
        if (overlay == 2) {
            text(140, 98, 800, 40, "战斗日志", 25, GOLD);
            int start = std::max(0, int(g.s.logs.size()) - 17);
            for (int i = start; i < int(g.s.logs.size()); ++i)
                text(144, 162 + (i - start) * 30, 972, 30, g.s.logs[i], 15, MUTED);
        }
        if (overlay == 3 && room.playing()) {
            text(140, 98, 810, 42, "双人远征 · 规则", 26, GOLD);
            text(145, 170, 966, 500,
                 "沿用单机十层地图，敌人生命、攻击和护盾不变。房主选路，双方一起前进。\n"
                 "每人有自己的牌组、金币和遗物。双方分别处理奖励、营火、商店和事件后再前进。\n\n"
                 "每轮按 P1、P2、敌方的顺序行动。自己的回合抽 5 张牌，获得 3 能量。\n"
                 "拖牌到存活的目标，或先点手牌再点敌人。自身牌可直接点击，空格结束回合。\n"
                 "每个敌人的血条下方会显示本轮意图和攻击目标。目标倒下后会改攻存活玩家。\n"
                 "护盾抵挡普通伤害，中毒在行动开始时结算。苔关卫中毒达到 5 层时会改为驱散。\n\n"
                 "倒下的旅人跳过回合。若队友获胜，下一站恢复四分之一生命。全员倒下则战败。\n"
                 "D 查看自己的牌组，L 查看公开战斗记录。联机离开房间后本局结束，不写入单机存档。",
                 19, MUTED);
        } else if (overlay == 3) {
            text(140, 98, 800, 40, "游戏规则", 25, GOLD);
            text(145, 154, 970, 550,
                 "每位旅人有独立的8张初始牌组，每轮3能量、抽5张。\n新增抽牌效果同样遵守牌堆规则：牌库空时洗回"
                 "弃牌堆，两堆均空则停止。\n攻击/"
                 "施毒牌需选中存活敌人；防御与过牌可单击或拖入战场。\n错误回合、目标或费用不足时，拒绝操作且"
                 "不消耗卡牌与能量。\n\n普通伤害先扣护盾；穿透伤害和中毒绕过护盾。\n玩家自己回合开始清盾：铸"
                 "盾人保留剩余的一半，雾药师清空。\n中毒在各单位自己的行动开始时扣血，再减少1层；雾药师毒伤减"
                 "半，向下取整。\n敌人行动前清除旧护盾，先结算中毒，再执行当前意图；架盾/"
                 "驱散回合不攻击。\n施毒、催化或萃取改变敌人状态时，会立即更新其意图；毒死的敌人停止行动。\n"
                 "\n初始无遗物。普通战、精英、第五层及最终首领掉落率依次为 20%、50%、80%、100%。\n"
                 "遗物自动装备，悬停图标查看效果。集齐后改为成长奖励。商店可花 40 金币移除一张牌。\n"
                 "击败熔炉心后可进入无尽余烬，保留成长并回满生命。每轮敌人生命 +30%，攻击与护盾 +15%。\n"
                 "空格结束回合，数字 1—5 选牌，D 牌组，L 日志，Esc 取消，F5 保存，F9 读取。",
                 17, MUTED);
        }
        if (overlay == 4 && room.playing()) {
            text(190, 250, 820, 52, "离开双人远征？", 30);
            text(190, 332, 880, 48, "双方都会离开本局，联机进度不会保存。", 18, MUTED);
            button({320, 445, 270, 54}, "确认离开", lan::Quit);
            button({670, 445, 270, 54}, "继续远征", 105, 0, true, true);
        } else if (overlay == 4) {
            text(190, 250, 820, 52, "返回主菜单？", 30);
            text(190, 332, 820, 48, "当前进度不会自动保存。可先关闭此面板，按F5保存。", 18, MUTED);
            button({320, 445, 270, 54}, "确认返回", 106, 0, true, true);
            button({670, 445, 270, 54}, "继续对决", 105);
        }
        if(overlay==5)leaderboard();
        if (overlay == 6) {
            text(140, 98, 800, 40, "设置", 25, GOLD);
            text(280, 176, 720, 40, "战斗表现与声音", 23);
            button({280, 236, 720, 51},
                   quickAnimations ? "动画速度：快速（点击切换）" : "动画速度：标准（点击切换）", 121, 0,
                   true, true);
            button({280, 307, 720, 51},
                   enlargeCards ? "手牌悬停放大：开启（点击切换）" : "手牌悬停放大：关闭（点击切换）", 122);
            button({280, 378, 720, 51},
                   soundEnabled ? "游戏音效：开启（点击切换）" : "游戏音效：关闭（点击切换）", 124);
            button({280, 449, 720, 51}, "音效音量：" + std::to_string(soundVolume) + "%（点击切换）", 125);
            text(280, 552, 730, 74,
                 audioAvailable ? "设置会自动保存在本机。"
                                : "未能打开声音设备，游戏仍可正常运行。\n可检查系统音频输出后重新启动。",
                 17, MUTED);
        }
    }
    static Box routeHit(const RouteNode &n) {return {n.x-52,n.y-23,104,59};}
    void routeMap(const Game &g) {
        const auto &s=g.s;
        const auto &nodes=RouteMap::nodes();
        std::array<RouteStatus,23> state{};
        for(int i=0;i<23;++i)state[i]=RouteMap::status(s,i);
        const int here=RouteMap::location(s);
        for(int pass=0;pass<2;++pass)for(auto &road:RouteMap::trails()){
            auto a=state[road.from],b=state[road.to];
            bool walked=a==RouteStatus::Visited && b==RouteStatus::Visited;
            bool next=road.from==here && b==RouteStatus::Available;
            bool missed=a==RouteStatus::Skipped || b==RouteStatus::Skipped || (a==RouteStatus::Visited && !walked && !next);
            if(int(walked||next)!=pass)continue;
            uint32_t color=walked?0x24594E:next?0xAB451C:missed?0xAC9272:0x805532;
            auto &p=road.points;
            for(size_t j=0;j+7<p.size();j+=6){
                auto at=[&](int axis,float t){
                    float u=1-t;
                    return int(std::round(u*u*u*p[j+axis]+3*u*u*t*p[j+axis+2]+
                                          3*u*t*t*p[j+axis+4]+t*t*t*p[j+axis+6]));
                };
                for(int k=0;k<20;++k){
                    if(!pass && (missed?k%4>=2:k%2==1))continue;
                    float t=k/20.f,v=(k+1)/20.f;
                    int x=at(0,t),y=at(1,t),xx=at(0,v),yy=at(1,v);
                    if(pass){line(x,y-2,xx,yy-2,0xFFE9AC);line(x,y+2,xx,yy+2,0xFFE9AC);}
                    line(x,y,xx,yy,color);
                    if(pass)line(x,y+1,xx,yy+1,color);
                }
            }
        }
        std::string hint="十层远征    ·    菱形可选     对勾已走     加号可达     叉号已错过";
        for(const auto& n:nodes){
            const int x=n.x,y=n.y;
            bool active=state[n.id]==RouteStatus::Available, done=state[n.id]==RouteStatus::Visited;
            bool missed=state[n.id]==RouteStatus::Skipped;
            bool hover=routeHit(n).contains(pointerX,pointerY);
            uint32_t edge=active?0x913C17:done?0x24594B:missed?0x967D60:0x70502D;
            if(active){
                ellipse(x-26,y-26,52,52,edge);
                ellipse(x-23,y-23,46,46,hover?0xFFF5B8:0xFFDA7E);
            }
            int size=active?46:missed?30:38;
            image({x-size/2,y-size/2,size,size},n.icon);
            if(missed)marks.back().opacity=105;
            int w=n.id==22?74:n.id==21?106:90;
            bevel({x-w/2,y+14,w,23},edge,4);
            bevel({x-w/2+1,y+15,w-2,21},active?0xFFE295:done?0xC5E5C6:missed?0xD4BB96:0xFFE6B9,3);
            text(x-w/2+7,y+15,w-8,22,n.name,16,missed?0x836E54:0x402916);
            int u=x+19,v=y-12;
            ellipse(u-8,v-8,16,16,edge);
            if(active)poly({{u,v-6},{u+5,v},{u,v+6},{u-5,v}},0xFFF1BD);
            else if(done){line(u-4,v,u-1,v+3,0xFFEDBA);line(u-1,v+3,u+4,v-4,0xFFEDBA);}
            else if(missed){line(u-3,v-3,u+3,v+3,0xFFEDBA);line(u-3,v+3,u+3,v-3,0xFFEDBA);}
            else{line(u-4,v,u+4,v,0xFFEDBA);line(u,v-4,u,v+4,0xFFEDBA);}
            if(hover)hint="第 "+std::to_string(s.cycle*10+n.layer+1)+" 层    "+n.name+"  ·  "+n.kind+"     "+
                (active?(room.canRoute()?"点击前往":"等待房主选路"):done?"已经走过":missed?"本次已错过":"后续可达");
            buttons.push_back({routeHit(n),int(Command::Route),n.id,active && room.canRoute()});
        }
        bevel({75,81,195,47},0x66452C,6);bevel({77,83,191,43},0xF1D7A2,5);
        text(96,91,172,31,"余烬行者 · 路线图",19,0x4D301A);
        if(s.cycle){
            panel({803,69,450,77});
            text(820,78,427,30,"无尽余烬 · 第 "+std::to_string(s.cycle+1)+" 轮     历史最高 "+std::to_string(records.best(room.playing()))+" 层",18,GOLD);
            text(821,112,425,28,"敌人生命 +"+std::to_string(30*s.cycle)+"%    攻击与护盾 +"+std::to_string(15*s.cycle)+"%",16);
        }
        bevel({318,745,650,29},0xF5DFAD,5);text(347,748,610,25,hint,16,0x4D301A);
    }
    void compose(const Game &g, int overlay = 0, int fallenTarget = -1) {
        marks.clear();
        buttons.clear();
        poses.clear();
        const auto &s = g.s;
        sceneIndex = sceneFor(s);
        themeIndex = s.phase == Phase::Menu ? 4 : s.phase == Phase::Map ? 1 : -1;
        const auto& location=World::nodes()[currentNode(s)];
        if(s.phase!=Phase::Menu && s.phase!=Phase::Map && *location.background)
            image({0,0,WIDTH,HEIGHT},location.background);
        else if (s.phase == Phase::Battle)
            battleBackground();
        else if (s.phase == Phase::Menu)
            image({0, 0, WIDTH, HEIGHT}, "menu-background.png");
        else if (s.phase == Phase::Map)
            image({0, 0, WIDTH, HEIGHT}, "map-background.png");
        else
            forest(0, 0, WIDTH, HEIGHT);
        if (s.phase == Phase::Menu) {
            if (room.online()) {
                lobby(g);
                return;
            }
            if (!choosingRole) {
                rect(402, 113, 476, 566, BG);
                text(518, 143, 310, 34, "EMBER PATH", 24, GOLD);
                text(478, 202, 390, 87, "余烬行者", 55);
                centeredButton(306, "开始对决", 110, true);
                centeredButton(377, "继续冒险", 101);
                centeredButton(448, "局域网合作", lan::Open);
                centeredButton(519, "冒险记录", 120);
                centeredButton(590, "设置", 123);
                rect(464, 704, 352, 42, BG);
                text(484, 714, 315, 25, "单机冒险 / 双人合作 · 按 H 查看规则", 16, INK);
            } else {
                rect(62, 70, 1156, 666, BG);
                text(103, 98, 1020, 48, "选择旅人", 34);
                text(104, 157, 1030, 29, "两种战斗方式，选一个出发。", 17, MUTED);
                for (int r = 0; r < 2; ++r) {
                    int x = 104 + r * 550;
                    panel({x, 217, 516, 358});
                    if (s.role == r) {
                        line(x + 18, 224, x + 498, 224, theme().accent);
                        line(x + 18, 567, x + 498, 567, theme().accent);
                    }
                    hero(x + 126, 514, r, 2);
                    text(x + 280, 268, 220, 37, r ? "雾药师" : "铸盾人", 28);
                    text(x + 280, 329, 220, 35, r ? "49 生命" : "54 生命", 19, GOLD);
                    text(x + 280, 385, 220, 120,
                         r ? "药性耐受\n自身中毒伤害减半。\n施毒与萃取组合。"
                           : "余盾守护\n保留一半剩余护盾。\n护盾与反击组合。",
                         17, MUTED);
                    buttons.push_back({{x, 217, 516, 358}, int(Command::Role), r, true});
                }
                button({104, 626, 260, 53}, "确认，进入冒险", 111, 0, true, true);
                button({920, 626, 280, 53}, "返回", 112);
            }
            if (s.notice.rfind("未找到有效存档", 0) == 0) {
                text(330, 752, 820, 38, "还没有存档，请先开始冒险。", 19, GOLD);
            }
            overlayView(g, overlay);
            return;
        }
        // Compact persistent controls; actor details live on the battlefield.
        rect(16, 12, 472, 49, BG);
        text(32, 24, 438, 31,
             "第 " + std::to_string(10*s.cycle+(s.phase==Phase::Map?std::min(10,s.stage+1):location.layer+1)) + " 层 · " +
                 (s.phase==Phase::Map?std::string("选择路线"):std::string(location.name)) + "    金币 " +
                 std::to_string(s.gold),
             18, INK);
        if (room.playing())
            partyBanner(s);
        button({756, 15, 98, 39}, "牌组", 102);
        button({862, 15, 98, 39}, "记录", 103);
        button({968, 15, 98, 39}, "设置", 123);
        button({1074, 15, 98, 39}, "菜单", int(Command::Menu));
        button({1180, 15, 84, 39}, "规则", 104);
        if (s.phase == Phase::Battle) {
            if (room.playing())
                partyActors(s);
            else {
                Box hb = heroBox(s.role);
                hb.x += int(heroOffset);
                contactShadow(hb);
                actorSprite(hb, s.role);
                marks.back().actor = -1;
                actorHud(hb, g.roleName(), s.hp, s.maxHp, s.block, s.playerPoison);
            }
            for (int i = 0; i < int(s.enemies.size()); ++i) {
                auto e = s.enemies[i];
                Box b = foeBox(i, int(s.enemies.size()), e.kind);
                if (e.hp <= 0 && i != fallenTarget) {
                    text(b.x + 25, 470, b.w, 35, "已击败", 17, MUTED);
                    continue;
                }
                for(const auto &hit:inFlight)if(hit.target==i){
                    e.hp=std::min(e.maxHp,e.hp+hit.damage);
                    e.block+=hit.shield;
                    e.poison=std::max(0,e.poison-hit.poison+hit.poisonSpent);
                }
                auto a = g.intent(i);
                b.x += a.damage ? int(enemyOffset) : 0;
                contactShadow(b);
                actorSprite(b, e.kind == 0 ? 2 : e.kind == 1 ? 3 : 4);
                marks.back().actor = i;
                std::string intent = a.name + " " +
                                     std::to_string(a.damage   ? a.damage
                                                    : a.shield ? a.shield
                                                               : a.purge);
                if (a.poison)
                    intent += " +毒" + std::to_string(a.poison);
                if (room.playing()) {
                    if (a.target >= 0)
                        intent += " → P" + std::to_string(a.target + 1);
                    actorHud(b, foeName(s,i), e.hp, e.maxHp, 0, 0, intent);
                    if (e.block || e.poison) {
                        int left = b.x + b.w / 2 - 100;
                        panel({left, b.y - 108, 200, 31});
                        text(left + 13, b.y - 103, 182, 23,
                             "护盾 " + std::to_string(e.block) + "    中毒 " + std::to_string(e.poison), 14,
                             TEAL);
                    }
                } else
                    actorHud(b, foeName(s,i), e.hp, e.maxHp, e.block, e.poison, intent);
                buttons.push_back({unitHitBox(b), int(Command::Target), i, s.enemies[i].hp>0 && !locked && room.canPlay()});
                if (s.selected >= 0 && selectedChoice(s)<0)
                    text(b.x - 5, 510, b.w + 20, 26, "松手释放到此目标", 13, GOLD);
            }
            ellipse(23, 642, 94, 94, theme().frame);
            ellipse(27, 646, 86, 86, theme().edge);
            ellipse(31, 650, 78, 78, theme().button);
            ellipse(37, 656, 66, 66, blend(theme().button, 0x8CC4BB, 16));
            text(45, 669, 70, 44, std::to_string(s.energy) + "/3", 28, theme().bright);
            poly({{66, 639}, {73, 629}, {80, 639}, {73, 645}}, theme().accent);
            panel({18, 744, 132, 28});
            text(30, 746, 113, 25, "牌库 " + std::to_string(s.drawCount), 15);
            panel({1120, 744, 142, 28});
            text(1132, 746, 120, 25, "弃牌 " + std::to_string(s.discardCount), 15);
            button({1080, 687, 182, 48},
                   locked           ? "结算与抽牌中…"
                   : room.pending   ? "同步中…"
                   : room.canPlay() ? "结束回合 / 空格"
                                    : "等待队友",
                   Command::EndTurn, 0, !locked && room.canPlay(), room.canPlay());
            fan(g);
            if (dragged >= 0 && dragged < int(s.hand.size()) && database()[s.hand[dragged].id].targeted) {
                for (int i = 0; i < int(s.enemies.size()); ++i) {
                    if (s.enemies[i].hp <= 0)
                        continue;
                    auto b = unitHitBox(foeBox(i, int(s.enemies.size()), s.enemies[i].kind));
                    if (b.contains(pointerX, pointerY)) {
                        auto origin = basePose(dragged, int(s.hand.size()));
                        line(int(origin.x), int(origin.y) - 119, pointerX, pointerY, TEAL);
                        ellipse(pointerX - 7, pointerY - 7, 14, 14, TEAL);
                        for (int x : {b.x, b.x + b.w})
                            for (int y : {b.y, b.y + b.h}) {
                                int dx = x == b.x ? 18 : -18, dy = y == b.y ? 18 : -18;
                                line(x, y, x + dx, y, theme().accent);
                                line(x, y, x, y + dy, theme().accent);
                            }
                    }
                }
            }
            if (!actionTitle.empty() && room.playing()) {
                panel({346, 76, 588, 103});
                text(373, 87, 528, 38, actionTitle, 23, GOLD);
                text(373, 130, 529, 36, actionDetail, 17);
            } else if (!actionTitle.empty()) {
                rect(408, 128, 468, 57, BG);
                text(432, 139, 430, 40, actionTitle, 24, GOLD);
                rect(350, 192, 580, 54, PANEL);
                text(369, 203, 546, 40, actionDetail, 17, INK);
            }
            if(!locked && selectedChoice(s)>=0){
                buttons.clear();
                if(selectedChoice(s)==int(adventure::Card::Scout)){
                    poses.clear();
                    panel({230,155,820,392});
                    text(275,178,740,42,"侦察 · 选择一张加入手牌，左侧为牌库顶",22,INK);
                    for(int i=0;i<int(s.scoutTop.size());++i)
                        card(s.scoutTop[i],{542+(2*i+1-int(s.scoutTop.size()))*120,236,196,244},int(Command::Choose),i);
                    button({540,492,200,42},"取消",Command::CancelChoice);
                }else{
                    panel({330,393,620,72});
                    text(358,414,440,37,"留一手 · 点击另一张手牌保留至下回合",19,INK);
                    button({800,407,130,42},"取消",Command::CancelChoice);
                }
            }else {if(!locked)tooltip(g);relicPanel(s);}
        } else if (s.phase == Phase::Map) {
            routeMap(g);
        } else if (s.phase == Phase::Reward) {
            rect(160, 88, 960, 123, BG);
            text(201, 109, 900, 45, "将这场胜利，编入牌组。", 31);
            std::string rewardName=s.stage==5?"首领奖励 · 二选一":World::nodes()[currentNode(s)].elite()?"精英奖励":"普通奖励";
            text(204,169,840,32,rewardName+"    胜利奖励 25 金币，选择一张牌加入牌组。",17,MUTED);
            for (int i = 0; i < int(s.rewards.size()); ++i)
                card(s.rewards[i], {535 + (2*i+1-int(s.rewards.size()))*137, 266, 210, 270}, int(Command::Reward), i);
            if(s.stage!=5)button({890, 665, 230, 48}, "跳过，不增加卡牌", Command::Reward, -1);
        } else if (s.phase == Phase::Camp) {
            sprite({472, 350, 230, 230}, 5);
            rect(145, 120, 990, 170, BG);
            text(182, 145, 920, 48, "营火旁，片刻喘息。", 32);
            text(184, 214, 900, 48, "炉火将为下一场战斗恢复22点生命。", 19, MUTED);
            button({470, 650, 340, 55}, "休息 · 恢复22生命", Command::CampHeal, 0, true, true);
        } else if (s.phase == Phase::Shop) {
            rect(160, 88, 960, 123, BG);
            text(201, 110, 900, 45, "旅人的旧物铺。", 31);
            text(204, 167, 840, 32, "每张40金币；离开后无法返回。", 17, MUTED);
            for (int i = 0; i < int(s.stock.size()); ++i) {
                card(s.stock[i], {260 + i * 275, 266, 210, 270}, int(Command::Buy), i, s.gold >= 40);
                panel({302 + i * 275, 547, 145, 40});
                text(323 + i * 275, 556, 113, 31, "40 金币", 19, GOLD);
            }
            button({138,660,285,51},"移除卡牌 · 40 金币",142,0,s.gold>=removePrice && s.deck.size()>1);
            button({960, 660, 230, 51}, "离开商店", Command::Leave, 0, true, true);
        } else if (s.phase == Phase::Event) {
            rect(170, 180, 940, 224, BG);
            if(currentNode(s)==21){
                text(210,216,850,53,"炉前整备台",33);
                text(210,301,820,61,"最后一次整备，恢复生命或带走一张职业牌。",20,MUTED);
                button({210,498,390,56},"补充药剂 · 恢复12生命",Command::EventChoice,0,true,true);
                button({680,498,390,56},s.role?"取得「取样」":"取得「回身斩」",Command::EventChoice,1);
            }else{
            text(210, 216, 850, 53, "旅人留下的赠礼", 33);
            text(210, 301, 820, 61, "一只药匣与一袋金币留在空着的摊位上。你可以带走其中一份。", 20, MUTED);
            button({210, 498, 390, 56}, "打开药匣 · 恢复12生命", Command::EventChoice, 0, true, true);
            button({680, 498, 390, 56}, "取走35金币", Command::EventChoice, 1);
            }
        } else {
            const bool won=s.phase==Phase::Victory;
            panel({185,166,910,467});
            text(278,214,780,64,won?"余烬重燃  ·  第 "+std::to_string(s.cleared())+" 层通关":"雾林记住了你。",38,GOLD);
            text(280,300,780,43,"已通关 "+std::to_string(s.cleared())+" 层      击败 "+std::to_string(s.kills)+" 名敌人      共 "+std::to_string(s.totalTurns)+" 回合",21);
            text(280,350,780,44,"生命 "+std::to_string(s.hp)+"/"+std::to_string(s.maxHp)+"      遗物 "+std::to_string(s.owned())+" 件      卡组 "+std::to_string(s.deck.size())+" 张      金币 "+std::to_string(s.gold),20);
            text(280,415,780,59,won?(room.playing()?"两人都选择继续才会进入下一轮。生命回满，保留牌组与成长。":"下一轮将回满生命并保留成长。敌人生命再增 30%，攻击与护盾再增 15%。"):"败因 · "+s.killer+"     历史最高 "+std::to_string(records.best(room.playing()))+" 层",17,MUTED);
            if(room.playing()){
                button({281,506,282,55},"离开房间",lan::Quit);
                button({604,506,388,55},!room.state.connected?"队友已离开":room.state.ready?"等待队友…":won?"进入无尽余烬":"再来一局",
                    won?int(Command::Endless):int(lan::Again),0,room.state.connected && !room.state.ready && !room.pending,true);
            } else {
                button({281,506,282,55},"结束冒险",106);
                button({604,506,388,55},won?"进入无尽余烬":"再次出发",won?int(Command::Endless):110,0,true,true);
            }
        }
        if (!s.notice.empty() && !locked &&
            (!room.playing() || (s.phase != Phase::Victory && s.phase != Phase::Defeat))) {
            rawRect(0, 773, 1280, 27, theme().paper);
            line(0, 774, 1280, 774, theme().edge);
            line(0, 799, 1280, 799, theme().frame);
            text(155, 776, 1010, 24, s.notice, 13, MUTED);
        }
        if(!overlay && selectedChoice(s)<0)celebrations(s);
        overlayView(g, overlay);
    }
};
#include "lan/CoopView.inl"
class Session {
    bool lanRequested_ = false;
    lan::Link link_;
    lan::Partner beforeMate_;
    bool pumpLan();
    void applyLan(lan::Snapshot);
    bool sendLan(lan::Op op, int value = 0, int target = -1);
    bool lanAction(int command, int value);
    void leaveLan(std::string reason = {});
    std::unique_ptr<Game> before_, pending_;
    Intent acted_;
    bool committed_ = false, poisonKill_ = false;
    float elapsed_ = 0;
    int animation_ = 0; // 0 idle, 1 enemy phase, 2 deal hand
    std::vector<Cue> sounds_;
    bool drawCuePlayed_ = false;
    void cue(Cue event) {
        if (sounds_.size() < 32)
            sounds_.push_back(event);
    }
    void cardCue(int id) {
        if (id < 0 || id >= int(database().size()))
            return;
        auto effect = database()[id].effects[0].type;
        cue(effect == EffectType::Draw                                      ? Cue::Draw
            : effect == EffectType::Cleanse                                 ? Cue::Cleanse
            : effect == EffectType::Block                                   ? Cue::Block
            : effect == EffectType::Poison || effect == EffectType::Distill ? Cue::Poison
                                                                            : Cue::Slash);
    }
    bool finalePending_=false;
    std::vector<Impact> impacts_;
    void playedCard(int id, int target, const Enemy &old, int blockBefore) {
        // applyLan calls this before replacing the previous snapshot. Its active
        // seat is the caster even on the last strike, when the new active seat is -1.
        const auto& previous = view.room.state;
        const int seat = view.room.playing() ? previous.active : 0;
        const int role = view.room.playing() && seat != previous.seat ? previous.mate.role : game.s.role;
        using C=adventure::Card;
        using M=CardMotion;
        if(id==int(C::Brace) || id==int(C::TacticalPlan)){
            const bool defend=id==int(C::Brace);
            Impact effect{ImpactKind::Guard,-1};
            effect.caster=seat;
            effect.motion=defend ? (role?M::Bubble:M::Bulwark) : (role?M::Brew:M::Forge);
            impacts_.push_back(effect);
            cue(defend ? (role?Cue::Bubble:Cue::Bulwark) : (role?Cue::Brew:Cue::Forge));
            return;
        }
        if (!database()[id].targeted || target < 0 || target >= int(game.s.enemies.size())) {
            cardCue(id);
            return;
        }
        const auto &now = game.s.enemies[target];
        auto hit = cardImpact(target, old.hp, old.block, old.poison, now.hp, now.block, now.poison);
        if (!hit.damage && !hit.shield && !hit.poison) {
            cardCue(id);
            return;
        }
        hit.caster=seat;
        hit.poisonSpent=std::max(0,old.poison-now.poison);
        hit.strength=std::min(6,old.poison);
        Cue sound=Cue::Slash;
        switch(static_cast<C>(id)){
        case C::Strike:hit.motion=role?M::Flask:M::Greatsword;sound=role?Cue::Flask:Cue::Greatsword;break;
        case C::ShieldBash:hit.motion=M::Bash;hit.strength=std::min(12,blockBefore);sound=Cue::Dash;break;
        case C::Riposte:hit.motion=M::Riposte;sound=Cue::Slash;break;
        case C::Sweep:hit.motion=M::Sweep;sound=Cue::Cleave;break;
        case C::ShieldEdge:hit.motion=M::Edge;sound=Cue::Dash;break;
        case C::ArmorPiercer:hit.motion=M::Pierce;sound=Cue::Pierce;break;
        case C::TurnSlash:hit.motion=M::Turn;hit.strength=blockBefore>0;sound=Cue::Cleave;break;
        case C::Shatter:hit.motion=M::Shatter;hit.strength=std::min(6,blockBefore);sound=Cue::ShatterStrike;break;
        case C::Feint:hit.motion=role?M::FeintDart:M::FeintBlade;sound=role?Cue::Needle:Cue::Slash;break;
        case C::Venom:hit.motion=M::Mist;sound=Cue::Poison;break;
        case C::Distill:hit.motion=M::Distill;sound=Cue::Extract;break;
        case C::SporeBurst:hit.motion=M::Spores;sound=Cue::SporeRain;break;
        case C::ToxicWard:hit.motion=M::Ward;sound=Cue::Bubble;break;
        case C::Catalyst:hit.motion=M::Catalyst;sound=Cue::Catalyze;break;
        case C::ToxicLance:hit.motion=M::Lance;sound=Cue::Needle;break;
        case C::Sample:hit.motion=M::Sample;sound=Cue::Extract;break;
        case C::Detonate:hit.motion=M::Detonate;sound=Cue::Ignite;break;
        case C::DualTincture:hit.motion=M::Dual;sound=Cue::Twin;break;
        default:break;
        }
        if(hit.targetedMotion()){
            if(hit.signature())hit.title=database()[id].name;
            impacts_.push_back(hit);cue(sound);return;
        }
        impacts_.push_back(hit);
        switch (hit.kind) {
        case ImpactKind::Break:
            cue(Cue::Shatter);
            break;
        case ImpactKind::Guard:
            cue(Cue::Block);
            break;
        case ImpactKind::Heavy:
            cue(Cue::Heavy);
            break;
        case ImpactKind::Venom:
            cue(Cue::Poison);
            break;
        case ImpactKind::Hit:
            cue(hit.defeated ? Cue::Heavy : Cue::Slash);
            break;
        }
    }
    std::string outcome_;
    int hoverCandidate_ = -2, unitTooltip_ = -2;
    float hoverElapsed_ = 0;
    uint64_t trackedRun_=0, eventRevision_=UINT64_MAX;
    int trackedFloor_=-1, trackedPhase_=-1, eventFloor_=-1, announcedDrop_=-1;
    bool dropSound_=false, brokeBest_=false;
    void trackAdventure(){
        const auto& s=game.s;
        if(s.runId!=trackedRun_ || s.phase==Phase::Menu){
            trackedRun_=s.runId;trackedFloor_=trackedPhase_=eventFloor_=announcedDrop_=-1;
            brokeBest_=false;view.discovery=false;view.recordMs=0;view.flashes.clear();dropSound_=false;
        }
        if(!s.runId || s.phase==Phase::Menu)return;
        const int floor=s.cleared();
        if(s.phase!=Phase::Reward && s.phase!=Phase::Victory){view.discovery=false;dropSound_=false;}
        if((s.phase==Phase::Reward || s.phase==Phase::Victory) && s.drop>=0 && announcedDrop_!=floor){
            announcedDrop_=floor;view.discovery=true;view.discoverMs=0;dropSound_=true;
        }
        if(s.phase==Phase::Battle || s.phase==Phase::Reward || s.phase==Phase::Victory || s.phase==Phase::Defeat){
            const int battleFloor=floor-int(s.phase==Phase::Reward || s.phase==Phase::Victory);
            if(eventFloor_!=battleFloor || eventRevision_!=s.revision){
                eventFloor_=battleFloor;eventRevision_=s.revision;
                for(auto& e:s.events){
                    float delay=view.flashes.empty()?0:std::min(0.f,view.flashes.back().age-170);
                    if(view.flashes.size()>=4)delay=std::min(delay,view.flashes[view.flashes.size()-4].age-1250);
                    view.flashes.push_back({e.id,e.detail,delay});
                }
            }
        }
        if(s.phase==Phase::Shop || s.phase==Phase::Camp || s.phase==Phase::Event)return;
        if(s.phase==Phase::Map && floor==trackedFloor_ && trackedPhase_==int(Phase::Victory))return;
        if(s.phase==Phase::Battle || (trackedFloor_==floor && trackedPhase_==int(s.phase)))return;
        trackedFloor_=floor;trackedPhase_=int(s.phase);
        if(!floor && s.phase!=Phase::Defeat)return;
        int mode=view.room.playing()?1:0;
        const auto& scores=view.records.rows[mode];
        if(!brokeBest_ && floor>view.records.best(mode) && !scores.empty() && scores.front().id!=s.runId){
            view.recordMs=1850;brokeBest_=true;
        }
        view.records.update(s,mode,recordPath);
    }
    void recordResult(Phase prior) {
        if (prior != Phase::Battle || game.s.phase == Phase::Battle)
            return;
        // Only an actual final battle transition can trigger the cinematic.
        // Loaded results, ordinary rewards and repeated LAN snapshots never arm it.
        finalePending_=game.s.boss && game.s.phase==Phase::Victory;
        if(!finalePending_)cue(game.s.phase == Phase::Defeat ? Cue::Lose : Cue::Win);
        if (online())
            return;
        std::time_t now = std::time(nullptr);
        std::tm *time = std::localtime(&now);
        std::ostringstream line;
        line << std::put_time(time, "%m-%d %H:%M") << "  " << game.roleName() << "  "
             << (game.s.phase == Phase::Defeat ? "战败" : "胜利") << "  第"
             << std::max(1, game.s.cleared() + (game.s.phase == Phase::Defeat ? 1 : 0)) << "层  " << game.s.turn
             << "回合";
        history.push_back(line.str());
        if (history.size() > 100)
            history.erase(history.begin());
        if (!historyPath.empty()) {
            std::ofstream out(std::filesystem::u8path(historyPath));
            for (auto &h : history)
                out << std::quoted(h) << '\n';
        }
    }
    void saveSettings() {
        if (settingsPath.empty())
            return;
        std::ofstream out(std::filesystem::u8path(settingsPath));
        out << "EMBER_SETTINGS_2 " << quickAnimations << ' ' << enlargeCards << ' ' << soundEnabled << ' '
            << soundVolume;
    }

    bool utilityHit(int x, int y) const {
        for (const auto &b : view.buttons)
            if (b.command != int(Command::Target) && b.box.contains(x, y))
                return true;
        return false;
    }
    int utilityHoverAt(int x, int y) const {
        for (int i = 0; i < int(view.buttons.size()); ++i) {
            const auto &b = view.buttons[i];
            if ((b.enabled || b.command==int(Command::Route)) && b.command != int(Command::Target) && b.box.contains(x, y))
                return i;
        }
        return -1;
    }
    bool beginEnemy() {
        if (game.s.phase != Phase::Battle)
            return false;
        before_ = std::make_unique<Game>(game);
        pending_ = std::make_unique<Game>(game);
        acted_ = {};
        for (int i = 0; i < int(game.s.enemies.size()); ++i) {
            auto a = game.intent(i);
            acted_.damage += a.damage;
            acted_.shield += a.shield;
            acted_.purge += a.purge;
        }
        acted_.name = "敌方行动";
        if (!pending_->endTurn()) {
            before_.reset();
            pending_.reset();
            return false;
        }
        poisonKill_ = std::all_of(pending_->s.enemies.begin(), pending_->s.enemies.end(),
                                  [](const Enemy &e) { return e.hp <= 0; });
        int lost = game.s.hp - pending_->s.hp;
        if (poisonKill_)
            outcome_ = "中毒击败敌人，攻击被中断";
        else if (acted_.damage)
            outcome_ = lost > 0
                           ? "本轮生命 −" + std::to_string(lost) + (game.s.playerPoison ? "（含中毒）" : "")
                           : "护盾挡住了攻击";
        else if (acted_.shield)
            outcome_ = "敌人架盾 +" + std::to_string(acted_.shield) + "，本轮不攻击";
        else
            outcome_ = "敌人驱散中毒，本轮不攻击";
        animation_ = 1;
        elapsed_ = 0;
        committed_ = false;
        drawCuePlayed_ = false;
        game.s.selected = -1;
        cue(Cue::Turn);
        return true;
    }

  public:
    bool takeFinale(){
        if(!finalePending_ || animating())return false;
        finalePending_=false;
        return game.s.phase==Phase::Victory && game.s.boss;
    }
    std::vector<Impact> takeImpacts() {
        std::vector<Impact> out;
        out.swap(impacts_);
        return out;
    }
    bool takeLanRequest() {
        const bool requested = lanRequested_;
        lanRequested_ = false;
        return requested;
    }
    bool inputAddress(int key);
    bool online() const { return view.room.online(); }
    Game game;
    View view;
    int overlay = 0, deckPage = 0;
    std::string savePath = "ember-save.dat";
    bool choosingRole = false;
    int hovered = -1, pressed = -1, dragged = -1, downX = 0, downY = 0, pointerX = 0, pointerY = 0;
    std::string historyPath, settingsPath, recordPath;
    std::vector<std::string> history;
    bool quickAnimations = false, enlargeCards = true, soundEnabled = true, audioAvailable = true;
    int soundVolume = 60;
    std::vector<Cue> takeSounds() {
        auto out = std::move(sounds_);
        sounds_.clear();
        return out;
    }
    void loadLocal() {
        history.clear();
        view.records.load(recordPath);
        if (!historyPath.empty()) {
            std::ifstream in(std::filesystem::u8path(historyPath));
            std::string line;
            while (history.size() < 100 && in >> std::quoted(line)) {
                if (line.size() > 1000)
                    break;
                history.push_back(line);
            }
        }
        std::ifstream settings(std::filesystem::u8path(settingsPath));
        std::string magic;
        bool quick, enlarge, enabled = true;
        int volume = 60;
        if (settings >> magic >> quick >> enlarge) {
            bool valid = magic == "EMBER_SETTINGS_1";
            if (magic == "EMBER_SETTINGS_2")
                valid = bool(settings >> enabled >> volume) && volume >= 0 && volume <= 100;
            if (valid) {
                quickAnimations = quick;
                enlargeCards = enlarge;
                soundEnabled = enabled;
                soundVolume = volume;
            }
        }
    }
    uint64_t pressRevision = 0;
    bool animating() const { return animation_ != 0; }
    void refresh() {
        trackAdventure();
        view.deckPage = deckPage;
        view.hovered = hovered;
        view.dragged = dragged;
        view.pointerX = pointerX;
        view.pointerY = pointerY;
        view.choosingRole = choosingRole;
        view.history = history;
        view.quickAnimations = quickAnimations;
        view.enlargeCards = enlargeCards;
        view.unitTooltip = unitTooltip_;
        view.soundEnabled = soundEnabled;
        view.soundVolume = soundVolume;
        view.audioAvailable = audioAvailable;
        view.locked = animating();
        view.hideHand = false;
        view.drawProgress = 1;
        view.enemyOffset = view.heroOffset = 0;
        view.actionTitle.clear();
        view.actionDetail.clear();
        const Game *visible = &game;
        Game frame;
        if (animation_ == 1 && before_ && elapsed_ < 800) {
            frame = *before_;
            frame.s.selected = -1;
            frame.s.hand.clear();
            frame.s.energy = 0;
            if (committed_) {
                frame.s.hp = game.s.hp;
                frame.s.block = game.s.block;
                frame.s.playerPoison = game.s.playerPoison;
                frame.s.enemies = game.s.enemies;
            }
            visible = &frame;
            view.hideHand = true;
            view.actionTitle = poisonKill_ ? "中毒结算" : "敌方回合";
            view.actionDetail =
                elapsed_ < 320
                    ? (acted_.damage ? "存活敌人依次行动，攻击合计 " + std::to_string(acted_.damage)
                                     : "正在" + acted_.name)
                    : outcome_;
            if (acted_.damage && !poisonKill_) {
                view.enemyOffset = elapsed_ < 320 ? -90.f * std::sin(elapsed_ / 320.f * 3.14159f) : 0;
                if (elapsed_ >= 320 && elapsed_ < 500)
                    view.heroOffset = std::sin(elapsed_ * .12f) * 6;
            }
        } else if (animating() && game.s.phase == Phase::Battle) {
            view.drawProgress = std::clamp((elapsed_ - (animation_ == 1 ? 800 : 0)) / 560.f, 0.f, 1.f);
            view.actionTitle = "你的回合 · 抽牌";
            view.actionDetail = "3 能量 · 当前手牌 "+std::to_string(game.s.hand.size())+" 张";
            if (online() && !view.room.canPlay()) {
                view.actionTitle = "队友回合";
                view.actionDetail = "队友正在抽牌";
            }
        }
        if (online() && animation_ == 1 && !committed_) {
            std::swap(beforeMate_, view.room.state.mate);
            view.compose(*visible, overlay);
            std::swap(beforeMate_, view.room.state.mate);
        } else
            view.compose(*visible, overlay);
    }
    bool tick(float milliseconds,bool cinematic=false) {
        if (online() && pumpLan())
            return true;
        if(cinematic)return false;
        bool visual=false;
        if(!animating() && !overlay){
            if(dropSound_){cue(Cue::Discovery);dropSound_=false;}
            if(view.discovery && view.discoverMs<1350){view.discoverMs+=milliseconds;visual=true;}
            if(view.recordMs>0){
                if(view.recordMs==1850)cue(Cue::Record);
                view.recordMs=std::max(0.f,view.recordMs-milliseconds);visual=true;
            }
            auto& list=view.flashes;
            if(!list.empty()){
                for(auto& f:list)f.age+=milliseconds;
                list.erase(std::remove_if(list.begin(),list.end(),[](auto& f){return f.age>=1250;}),list.end());
                visual=true;
            }
        }
        if (!animating()) {
            if (hoverCandidate_ != -2 && unitTooltip_ != hoverCandidate_) {
                hoverElapsed_ += milliseconds;
                if (hoverElapsed_ >= 420) {
                    unitTooltip_ = hoverCandidate_;
                    refresh();
                    return true;
                }
            }
            if(visual)refresh();return visual;
        }
        elapsed_ += std::max(0.f, milliseconds) * (quickAnimations ? 1.65f : 1.f);
        if (animation_ == 1 && !committed_ && elapsed_ >= 320) {
            Phase prior = game.s.phase;
            int hpBefore = game.s.hp;
            bool poisonTick = false;
            int incoming = 0;
            for (size_t i = 0; i < game.s.enemies.size() && i < pending_->s.enemies.size(); ++i) {
                const auto &old = game.s.enemies[i];
                const auto &now = pending_->s.enemies[i];
                if (now.hp < old.hp) {
                    impacts_.push_back({ImpactKind::Venom, int(i), old.hp - now.hp, 0, 0, now.hp == 0});
                    poisonTick = true;
                }
                if (now.hp > 0 && (!online() || game.intent(int(i)).target == view.room.state.seat))
                    incoming += game.intent(int(i)).damage;
            }
            const int lost = hpBefore - pending_->s.hp;
            if (lost > 0)
                impacts_.push_back({incoming == 0 ? ImpactKind::Venom
                                    : lost >= 10  ? ImpactKind::Heavy
                                                  : ImpactKind::Hit,
                                    -1, lost});
            else if (incoming > 0 && game.s.block >= incoming)
                impacts_.push_back({ImpactKind::Guard, -1, 0, incoming});
            game = std::move(*pending_);
            pending_.reset();
            committed_ = true;
            if (poisonTick)
                cue(Cue::Poison);
            if (game.s.hp < hpBefore)
                cue(incoming == 0 ? Cue::Poison : lost >= 10 ? Cue::Heavy : Cue::Hit);
            else if (online() && view.room.state.mate.hp < beforeMate_.hp) cue(Cue::Hit);
            else if ((acted_.damage && !poisonKill_) || acted_.shield)
                cue(Cue::Block);
            if (acted_.purge && !poisonKill_)
                cue(Cue::Cleanse);
            recordResult(prior);
        }
        if (animation_ == 1 && elapsed_ >= 800 && !drawCuePlayed_ && game.s.phase == Phase::Battle) {
            if (view.room.canPlay())
                cue(Cue::Draw);
            drawCuePlayed_ = true;
        }
        if ((animation_ == 1 && (elapsed_ >= 1360 || (elapsed_ >= 800 && game.s.phase != Phase::Battle))) ||
            (animation_ == 2 && elapsed_ >= 560)) {
            animation_ = 0;
            before_.reset();
            pending_.reset();
        }
        refresh();
        return true;
    }
    void cancel() {
        pressed = dragged = hovered = -1;
        hoverCandidate_ = unitTooltip_ = -2;
        refresh();
    }
    void pointerDown(int x, int y) {
        pointerX = downX = x;
        pointerY = downY = y;
        pressed = dragged = -1;
        if (!animating() && !overlay && view.room.canPlay() && game.s.phase == Phase::Battle &&
            !utilityHit(x, y)) {
            pressed = view.handHit(x, y);
            pressRevision = game.s.revision;
        }
        refresh();
    }
    bool pointerMove(int x, int y) {
        int oldHover = hovered, oldDrag = dragged, oldButton = utilityHoverAt(pointerX, pointerY);
        bool changed = (pointerX != x || pointerY != y);
        pointerX = x;
        pointerY = y;
        if (animating())
            return false;
        if (pressed >= 0 && std::abs(x - downX) + std::abs(y - downY) > 8)
            dragged = pressed;
        if (dragged < 0 && !overlay && game.s.phase == Phase::Battle && !utilityHit(x, y))
            hovered = view.handHit(x, y);
        else
            hovered = -1;
        int unit = -2;
        if (hovered < 0 && dragged < 0 && !overlay && game.s.phase == Phase::Battle) {
            if (view.room.playing()) {
                auto &room = view.room.state;
                if (View::unitHitBox(View::partyBox(room.seat, game.s.role)).contains(x, y))
                    unit = -1;
                if (View::unitHitBox(View::partyBox(1 - room.seat, room.mate.role)).contains(x, y))
                    unit = -3;
            } else if (View::unitHitBox(View::heroBox(game.s.role)).contains(x, y))
                unit = -1;
            for (int i = 0; i < int(game.s.enemies.size()); ++i)
                if (game.s.enemies[i].hp > 0 &&
                    View::unitHitBox(View::foeBox(i, int(game.s.enemies.size()), game.s.enemies[i].kind))
                        .contains(x, y))
                    unit = i;
        }
        bool tooltipDirty = false;
        if (unit != hoverCandidate_) {
            hoverCandidate_ = unit;
            unitTooltip_ = -2;
            hoverElapsed_ = 0;
            tooltipDirty = true;
        }
        if (oldDrag < 0 && dragged >= 0)
            cue(Cue::Pick);
        bool dirty = (changed && (overlay==1 || (game.s.phase==Phase::Battle && (y<=115 || view.pointerY<=115)))) || oldButton != utilityHoverAt(x, y) || tooltipDirty || oldHover != hovered ||
                     oldDrag != dragged || (dragged >= 0 && changed) || (unitTooltip_ != -2 && changed);
        if (dirty)
            refresh();
        return dirty;
    }
    bool pointerUp(int x, int y) {
        int source = pressed;
        bool wasDrag = dragged >= 0;
        pressed = dragged = hovered = -1;
        pointerX = x;
        pointerY = y;
        if (animating())
            return false;
        if (wasDrag) {
            if (overlay || game.s.phase != Phase::Battle) {
                refresh();
                return false;
            }
            int target = -1;
            for (auto b : view.buttons)
                if (b.command == int(Command::Target) && b.enabled && b.box.contains(x, y))
                    target = b.value;
            if (game.s.revision != pressRevision) {
                game.s.notice = "战斗已更新，旧拖牌已取消。";
                refresh();
                return false;
            }
            if (source < 0 || source >= int(game.s.hand.size())) {
                refresh();
                return false;
            }
            bool needs = database()[game.s.hand[source].id].targeted;
            if ((needs && target < 0) || (!needs && !Box{0, 62, 1280, 575}.contains(x, y))) {
                game.s.notice = "未放入有效区域，卡牌已退回。";
                cue(Cue::Return);
                refresh();
                return false;
            }
            if(choiceCard(game.s.hand[source].id))return action(int(Command::SelectCard),source);
            if(selectedChoice(game.s)==int(adventure::Card::Reserve))return action(int(Command::SelectCard),source);
            if (online())
                return view.room.canPlay() && sendLan(lan::Op::Play, source, needs ? target : -1);
            Enemy old = needs ? game.s.enemies[target] : Enemy{};
            int playedId = game.s.hand[source].id;
            const int blockBefore=game.s.block;
            Phase prior = game.s.phase;
            bool ok = game.playChecked(source, target, pressRevision) == adventure::Error::None;
            if (ok)
                playedCard(playedId, target, old, blockBefore);
            else
                cue(Cue::Return);
            recordResult(prior);
            refresh();
            return ok;
        }
        if (source >= 0)
            return action(int(Command::SelectCard), source);
        return click(x, y);
    }
    bool action(int command, int value = 0) {
        if (animating())
            return false;
        if(selectedChoice(game.s)>=0 && !overlay){
            if(command==int(Command::CancelChoice)){
                game.s.selected=-1;game.s.notice.clear();cancel();return true;
            }
            if(command==int(Command::SelectCard)){
                if(selectedChoice(game.s)==int(adventure::Card::Reserve) && value==game.s.selected)
                    return action(int(Command::CancelChoice));
                command=int(Command::Choose);
            } else if(command!=int(Command::Choose))return false;
        }
        if(command==140 && view.discovery){
            view.discovery=false;cue(Cue::Click);refresh();return true;
        }
        if(command==141 && overlay==5 && value>=0 && value<=2){
            view.board=value;refresh();return true;
        }
        if(command==142 && game.s.phase==Phase::Shop && !overlay){
            overlay=7;view.removeIndex=-1;deckPage=0;refresh();return true;
        }
        if(command==143 && overlay==7 && value>=0 && value<int(game.s.deck.size())){
            view.removeIndex=value;refresh();return true;
        }
        if(command==144 && overlay==7 && value==view.removeIndex){
            overlay=0;view.removeIndex=-1;return action(int(Command::Remove),value);
        }
        if (command == kOpenLan) {
            if (game.s.phase != Phase::Menu || choosingRole || overlay)
                return false;
            lanRequested_ = true;
            cue(Cue::Click);
            return true;
        }
        hoverCandidate_ = unitTooltip_ = -2;
        if (command == lan::Open ||
            (online() && (!view.room.playing() ||
                          !(command == 102 || command == 103 || command == 104 || command == 105 ||
                            command == 123 || command == 121 || command == 122 || command == 124 ||
                            command == 125 || command == 128 || command == 129)))) {
            pressed = dragged = hovered = -1;
            return lanAction(command, value);
        }
        if (command == 124) {
            soundEnabled = !soundEnabled;
            saveSettings();
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 125) {
            soundVolume = soundVolume == 30 ? 60 : soundVolume == 60 ? 90 : 30;
            saveSettings();
            cue(Cue::Click);
            refresh();
            return true;
        }

        if (command == 120) {
            view.board=0;
            overlay = 5;
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 123) {
            overlay = 6;
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 121) {
            quickAnimations = !quickAnimations;
            saveSettings();
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 122) {
            enlargeCards = !enlargeCards;
            saveSettings();
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command != 100)
            pressed = dragged = hovered = -1;
        if (command == 110) {
            if (game.s.phase != Phase::Menu)
                game.dispatch(Command::Menu);
            choosingRole = true;
            overlay = 0;
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 111) {
            if (!choosingRole)
                return false;
            choosingRole = false;
            bool ok = game.dispatch(Command::Start);
            cue(Cue::Click);
            refresh();
            return ok;
        }
        if (command == 112) {
            choosingRole = false;
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 100) {
            game.s.notice = game.save(savePath) ? "存档成功。" : "保存失败：请检查目录是否可写。";
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 101) {
            bool ok = game.load(savePath);
            if (ok) {
                trackedRun_=0;
                overlay = 0;
                choosingRole = false;
            }
            game.s.notice = ok ? "存档已恢复，牌序与随机状态保持一致。" : "未找到有效存档，当前进度未改变。";
            cue(ok ? Cue::Click : Cue::Return);
            refresh();
            return ok;
        }
        if (command == 128 || command == 129) {
            if(overlay!=1 && overlay!=7)return false;
            int per=overlay==7?12:15;
            int pages=std::max(1,(int(game.s.deck.size())+per-1)/per);
            deckPage = std::clamp(deckPage + (command == 128 ? -1 : 1), 0, pages - 1);
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 102 || command == 103 || command == 104) {
            overlay = command - 101;
            deckPage = 0;
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 105) {
            overlay = 0;
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (command == 106) {
            overlay = 0;
            choosingRole = false;
            game.dispatch(Command::Menu);
            cue(Cue::Click);
            refresh();
            return true;
        }
        if (overlay)
            return false;
        if (command == int(Command::Menu) && game.s.phase != Phase::Menu) {
            overlay = 4;
            refresh();
            return true;
        }
        if (command == int(Command::EndTurn)) {
            bool ok = beginEnemy();
            refresh();
            return ok;
        }
        int playedId = -1;
        auto revision = game.s.revision;
        if (command == int(Command::SelectCard) && value >= 0 && value < int(game.s.hand.size()) &&
            !database()[game.s.hand[value].id].targeted)
            playedId = game.s.hand[value].id;
        if ((command == int(Command::Target) || command==int(Command::Choose)) && game.s.selected >= 0 &&
            game.s.selected < int(game.s.hand.size()))
            playedId = game.s.hand[game.s.selected].id;
        const Enemy old = command == int(Command::Target) && value >= 0 && value < int(game.s.enemies.size())
                              ? game.s.enemies[value]
                              : Enemy{};
        Phase prior = game.s.phase;
        const int blockBefore=game.s.block;
        bool ok = game.dispatch(static_cast<Command>(command), value);
        if (ok && game.s.revision != revision && playedId >= 0)
            playedCard(playedId, command==int(Command::Choose)?-1:value, old, blockBefore);
        else if (ok && command == int(Command::SelectCard))
            cue(Cue::Pick);
        else if (ok)
            cue(Cue::Click);
        recordResult(prior);
        if (ok && prior != Phase::Battle && game.s.phase == Phase::Battle) {
            animation_ = 2;
            elapsed_ = 0;
            cue(Cue::Draw);
        }
        refresh();
        return ok;
    }
    bool click(int x, int y) {
        if (animating())
            return false;
        auto buttons = view.buttons;
        for (auto i = buttons.rbegin(); i != buttons.rend(); ++i)
            if (i->command != int(Command::Target) && i->box.contains(x, y)) {
                if (i->enabled)
                    return action(i->command, i->value);
                return false;
            }
        if (!overlay && game.s.phase == Phase::Battle) {
            int index = view.handHit(x, y);
            if (index >= 0)
                return action(int(Command::SelectCard), index);
        }
        for (auto i = buttons.rbegin(); i != buttons.rend(); ++i) {
            if (i->enabled && i->box.contains(x, y))
                return action(i->command, i->value);
        }
        return false;
    }
};
#include "lan/CoopSession.inl"
} // namespace ember
