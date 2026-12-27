#pragma once

#include "coop/LanSession.hpp"
#include "2d/CCScene.h"

namespace cocos2d::ui { class EditBox; }

namespace coop {

class LanScene final : public cocos2d::Scene {
public:
    static LanScene* create(BattleFactory factory, std::function<void()> back = {});
    void update(float dt) override;

private:
    LanScene(BattleFactory factory, std::function<void()> back);

    void rebuild();
    void connectionForm();
    void lobby();
    void combat();
    void combatFeedback();
    void openRoom(bool host);

    void panel(float x, float y, float width, float height, const cocos2d::Color4F& color);
    void text(const std::string& value, float x, float y, float width, float height,
              float size, const cocos2d::Color3B& color = cocos2d::Color3B::WHITE);
    void button(const std::string& title, float x, float y, float width,
                std::function<void()> action, bool enabled = true, bool emphasis = false);
    cocos2d::ui::EditBox* field(const std::string& value, float x, float y, float width,
                                int maxLength, bool numeric);

    LanSession session_;
    std::function<void()> back_;
    std::optional<BattleView> previousBattle_;
    cocos2d::Node* effects_ = nullptr;
    cocos2d::Node* content_ = nullptr;
    cocos2d::ui::EditBox* ipField_ = nullptr;
    cocos2d::ui::EditBox* portField_ = nullptr;
    std::uint64_t drawnChange_ = 0;
    std::size_t page_ = 0;
    std::uint32_t target_ = 0;
    std::string ipv4_ = "127.0.0.1";
    std::string port_ = std::to_string(kDefaultPort);
    std::string formError_;
    bool needsDraw_ = true;
};

}  // namespace coop
