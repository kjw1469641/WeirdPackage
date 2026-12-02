"""Creates the warehouse shop's catalog items (UShopItemDefinition) in /Game/Shop (shop phases 1 and 2, 2026-11-27).

Numbers are the first values from Docs/Claude/SHOP_DESIGN.md; 진우 will tune them in the assets. Re-running overwrites
the fields below. Commandlet (editor closed). Verifies by reading back; ends with [ShopItems] SUCCESS.
"""
import unreal

DIR = "/Game/Shop"
eal = unreal.EditorAssetLibrary

# (asset, id, name, description, category, price, effect, amount, max count, box colour)
ITEMS = (
    ("DA_Shop_HealthUpgrade", "HealthUpgrade", "체력 강화", "최대 체력 +25. 상자를 연 사람만 오릅니다.", "업그레이드",
     300, "HEALTH_UPGRADE", 25.0, 4, (0.75, 0.18, 0.14)),
    ("DA_Shop_StaminaUpgrade", "StaminaUpgrade", "스태미나 강화", "최대 스태미나 +25. 더 오래 달리고 더 자주 뜁니다.", "업그레이드",
     250, "STAMINA_UPGRADE", 25.0, 4, (0.85, 0.66, 0.12)),
    ("DA_Shop_SpeedUpgrade", "SpeedUpgrade", "다리 강화", "걷기와 달리기 속도 +7%.", "업그레이드",
     250, "SPEED_UPGRADE", 0.07, 3, (0.18, 0.38, 0.75)),
    ("DA_Shop_HealKit", "HealKit", "회복 키트", "열면 1개를 받습니다. [H]로 체력 50 회복. 3개까지 들 수 있습니다.", "소모품",
     100, "HEAL_KIT", 50.0, 3, (0.25, 0.6, 0.3)),
    # Phase 2: tools ([G] on the held box), flashlight upgrade, cosmetic.
    ("DA_Shop_Cushion", "Cushion", "완충재", "들고 있는 상자에 감습니다([G]). 그 상자가 받는 충격이 절반. 출발해도 남습니다.", "도구",
     80, "CUSHION", 0.5, 3, (0.85, 0.85, 0.8)),
    ("DA_Shop_Tape", "Tape", "테이프", "들고 있는 파손 상자를 고칩니다([G]). 감점과 수당을 돌려받습니다. 터진 상자는 못 고칩니다.", "도구",
     150, "TAPE", 1.0, 2, (0.55, 0.42, 0.25)),
    ("DA_Shop_BrightFlashlight", "BrightFlashlight", "밝은 손전등", "손전등이 40% 더 밝고, 더 멀리, 더 넓게 비춥니다.", "업그레이드",
     200, "FLASHLIGHT_UPGRADE", 0.4, 2, (0.95, 0.9, 0.55)),
    ("DA_Shop_UniformColor", "UniformColor", "유니폼 색", "모자와 조끼 색을 바꿉니다. 색을 고르고 주문하세요. 게임 오버가 나도 남습니다.", "꾸미기",
     60, "UNIFORM_COLOR", 0.0, 1, (0.6, 0.6, 0.6)),
    # Hand cart (2026-12-01): a team tool, the box rolls out a cart. Lost if left in the neighbourhood.
    ("DA_Shop_HandCart", "HandCart", "손수레", "상자를 열면 손수레가 나옵니다. [E]로 잡고 밀다가 [E]로 놓으면 그대로 굴러갑니다. 트럭 짐칸에 실어 가세요. 동네에 두고 오면 잃어버립니다.", "도구",
     300, "HAND_CART", 0.0, 2, (0.16, 0.42, 0.06)),
)

# Cosmetic colour choices, in catalog order: red, orange, yellow, green, blue, purple. Written as sRGB (how they look) and
# stored as linear (what the material and Slate expect). Until 2026-12-02 the sRGB numbers went in as linear, so the
# uniforms came out pale ("유니폼 색 옅음").
UNIFORM_COLORS_SRGB = ((0.75, 0.10, 0.08), (0.90, 0.40, 0.06), (0.90, 0.75, 0.12), (0.15, 0.50, 0.20), (0.12, 0.30, 0.80),
                       (0.42, 0.16, 0.62))


def srgb_to_linear(c):
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


UNIFORM_COLORS = tuple(tuple(round(srgb_to_linear(c), 4) for c in rgb) for rgb in UNIFORM_COLORS_SRGB)


def log(message):
    unreal.log("[ShopItems] {}".format(message))


def main():
    if not hasattr(unreal, "ShopItemDefinition"):
        log("FAILED: UShopItemDefinition missing (build the C++ first)")
        return
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    ok = True
    for asset, item_id, name, desc, category, price, effect, amount, max_count, color in ITEMS:
        path = DIR + "/" + asset
        if eal.does_asset_exist(path):
            item = eal.load_asset(path)
        else:
            factory = unreal.DataAssetFactory()
            factory.set_editor_property("data_asset_class", unreal.ShopItemDefinition)
            item = tools.create_asset(asset, DIR, unreal.ShopItemDefinition, factory)
        item.set_editor_property("item_id", item_id)
        item.set_editor_property("display_name", name)
        item.set_editor_property("description", desc)
        item.set_editor_property("category_name", category)
        item.set_editor_property("price", price)
        item.set_editor_property("effect", getattr(unreal.ShopItemEffect, effect))
        item.set_editor_property("effect_amount", amount)
        item.set_editor_property("max_count", max_count)
        item.set_editor_property("box_color", unreal.LinearColor(color[0], color[1], color[2], 1.0))
        if effect == "UNIFORM_COLOR":
            item.set_editor_property("color_choices", [unreal.LinearColor(c[0], c[1], c[2], 1.0) for c in UNIFORM_COLORS])
        eal.save_asset(path, only_if_is_dirty=False)

        check = eal.load_asset(path)
        good = (str(check.get_editor_property("item_id")) == item_id and check.get_editor_property("price") == price
                and str(check.get_editor_property("display_name")) == name
                and check.get_editor_property("effect") == getattr(unreal.ShopItemEffect, effect)
                and (effect != "UNIFORM_COLOR" or [(round(c.r, 4), round(c.g, 4), round(c.b, 4))
                                                   for c in check.get_editor_property("color_choices")] == list(UNIFORM_COLORS)))
        if effect == "UNIFORM_COLOR":
            log("uniform colours (linear) {}".format(UNIFORM_COLORS))
        log("{} {} price {} amount {} max {} -> {}".format(asset, name, price, amount, max_count, "ok" if good else "BAD"))
        ok = ok and good
    log("SUCCESS" if ok else "FAILED: read-back mismatch")


if __name__ == "__main__":
    main()
