"""Creates the warehouse shop's catalog items (UShopItemDefinition) in /Game/Shop (shop phase 1, 2026-11-27).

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
)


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
        eal.save_asset(path, only_if_is_dirty=False)

        check = eal.load_asset(path)
        good = (str(check.get_editor_property("item_id")) == item_id and check.get_editor_property("price") == price
                and str(check.get_editor_property("display_name")) == name
                and check.get_editor_property("effect") == getattr(unreal.ShopItemEffect, effect))
        log("{} {} price {} amount {} max {} -> {}".format(asset, name, price, amount, max_count, "ok" if good else "BAD"))
        ok = ok and good
    log("SUCCESS" if ok else "FAILED: read-back mismatch")


if __name__ == "__main__":
    main()
