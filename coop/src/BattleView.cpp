#include "coop/Battle.hpp"

namespace coop {

const char* name(Slot slot) {
    switch (slot) {
        case Slot::Host: return "房主";
        case Slot::Guest: return "客机";
        case Slot::None: return "无";
    }
    return "未知座位";
}

const char* name(Hero hero) {
    switch (hero) {
        case Hero::Sentinel: return "铸盾人";
        case Hero::Alchemist: return "雾药师";
    }
    return "未知角色";
}

const char* name(EnemyKind enemy) {
    switch (enemy) {
        case EnemyKind::RidgeHound: return "裂岭兽";
        case EnemyKind::MossWarden: return "苔关卫";
        case EnemyKind::FurnaceHeart: return "熔炉心";
    }
    return "未知敌人";
}

std::string describeIntent(const EnemyIntent& intent) {
    const auto amount = std::to_string(intent.amount);
    switch (intent.kind) {
        case IntentKind::Wait:
            return "无待执行行动";
        case IntentKind::Guard:
            return "获得 " + amount + " 点护盾";
        case IntentKind::Purge:
            return "驱散至多 " + amount + " 层中毒";
        case IntentKind::Attack: {
            const std::string target = intent.targets[0] && intent.targets[1]
                ? "两位玩家" : (intent.targets[0] ? "房主" : "客机");
            std::string description = "攻击" + target + "，伤害 " + amount;
            if (intent.poisonOnHit > 0) {
                description += "，附加中毒 " + std::to_string(intent.poisonOnHit);
            }
            return description;
        }
    }
    return "未知意图";
}

}  // namespace coop
