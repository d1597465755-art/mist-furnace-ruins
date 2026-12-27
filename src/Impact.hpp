#pragma once
#include <algorithm>
#include <string>

namespace ember {
enum class ImpactKind { Hit, Heavy, Guard, Break, Venom };
enum class CardMotion { None, Greatsword, Flask, Bulwark, Bubble, Forge, Brew,
    Bash, Riposte, Sweep, Edge, Pierce, Turn, Shatter, FeintBlade, FeintDart,
    Mist, Distill, Spores, Ward, Catalyst, Lance, Sample, Detonate, Dual };
struct Impact {
    ImpactKind kind;
    int target; // -1 is the adventurer, otherwise the enemy slot
    int damage = 0, shield = 0, poison = 0;
    bool defeated = false;
    CardMotion motion = CardMotion::None;
    int caster = 0;
    int poisonSpent=0, strength=0;
    std::string title;
    bool targetedMotion() const {return target>=0 && motion!=CardMotion::None;}
    bool advanced() const {return motion>=CardMotion::Bash;}
    bool signature() const {
        using M=CardMotion;
        return motion==M::Sweep || motion==M::Pierce || motion==M::Shatter ||
               motion==M::Catalyst || motion==M::Detonate || motion==M::Dual ||
               motion==M::Lance || motion==M::Spores;
    }
    bool forceful() const { return kind == ImpactKind::Heavy || kind == ImpactKind::Break || defeated; }
    std::string caption() const {
        std::string text;
        if (defeated) text = "击败 ";
        if (kind == ImpactKind::Break) text += "破盾 ";
        if (motion==CardMotion::Pierce) text += "穿透 ";
        if (damage > 0) text += "−" + std::to_string(damage);
        if (shield > 0 && kind != ImpactKind::Break) text += (motion==CardMotion::FeintBlade || motion==CardMotion::FeintDart ? " 减盾 " : " 格挡 ") + std::to_string(shield);
        if (poison > 0) text += " 毒 +" + std::to_string(poison);
        if (poisonSpent) text += " 毒 −" + std::to_string(poisonSpent);
        return text;
    }
};
inline Impact cardImpact(int target, int hp, int block, int poison, int newHp, int newBlock, int newPoison) {
    const int damage = std::max(0, hp - newHp);
    const int absorbed = std::max(0, block - newBlock);
    const auto kind = absorbed && !newBlock ? ImpactKind::Break :
        absorbed && !damage ? ImpactKind::Guard :
        damage >= 10 ? ImpactKind::Heavy : damage ? ImpactKind::Hit : ImpactKind::Venom;
    return {kind, target, damage, absorbed, std::max(0, newPoison - poison), hp > 0 && newHp == 0};
}
}
