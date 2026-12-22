"""First-person camera height per courier look (2026-12-21, 진우 "카메라 높이 맞추기"): CameraHeightOffset = this body's
eye height minus A1's. Eye heights (centre of the Eye_Dark material, cm from the feet) were measured in Blender from the
2026-12-20 FBX exports (E:/unreal/.wp-claude/scratch/eye/mat_ranges.py): A 141.2, B 130.6, C 128.5, D 136.7.
A1's camera sits 154 cm up (capsule +64), 13 cm over its eyes; the others keep that same 13 cm.
Commandlet; verifies by reading back; ends with [CourierLookCamera] SUCCESS."""
import unreal

EYE = {"A": 141.2, "B": 130.6, "C": 128.5, "D": 136.7}
FOLDER = "/Game/Character/CourierLooks"


def log(m):
    print("[CourierLookCamera] {}".format(m))


def main():
    ok = True
    for key, eye in EYE.items():
        path = "{}/DA_CourierLook_{}".format(FOLDER, "A1" if key == "A" else key)
        da = unreal.EditorAssetLibrary.load_asset(path)
        if not da:
            log("missing {}".format(path))
            ok = False
            continue
        offset = round(eye - EYE["A"], 1)
        da.set_editor_property("camera_height_offset", offset)
        if abs(da.get_editor_property("camera_height_offset") - offset) > 0.01:
            log("{} did not take {}".format(key, offset))
            ok = False
            continue
        unreal.EditorAssetLibrary.save_loaded_asset(da, only_if_is_dirty=False)
        log("{} camera_height_offset {}".format(key, offset))
    if ok:
        log("SUCCESS")
    else:
        log("FAILED")


main()
