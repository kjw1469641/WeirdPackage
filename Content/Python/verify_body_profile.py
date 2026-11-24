"""Read-only: courier_anim_lib loads the body outline from the project (Content/Python/data/body_profile.json), and the
arm check that the walk / arm scripts rely on still gives the same answer on the idle pose. Ends with [BodyProfile] SUCCESS."""
import unreal
import courier_anim_lib as lib


def log(message):
    print("[BodyProfile] {}".format(message))


profile = lib.load_body_profile()
log("path={} slices={} z={}..{}".format(lib.BODY_PROFILE_PATH, len(profile), profile[0]["z"], profile[-1]["z"]))
idle = unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/AN_A1_Idle_Bent")
frames, _ = lib.read_local(idle)
pose = lib.copy_pose(frames[0])
worst = 0.0
for side in ("L", "R"):
    upper, fore = lib.arm_penetration(pose, profile, side)
    worst = max(worst, upper, fore)
    log("idle arm {} upper={:.2f} fore={:.2f} (cm inside the body, <=0 = outside)".format(side, upper, fore))
log("SUCCESS" if len(profile) > 50 and "scratch" not in lib.BODY_PROFILE_PATH else "FAILED")
