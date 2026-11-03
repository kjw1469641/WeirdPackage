import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"


def safe_property(obj, name):
    try:
        return obj.get_editor_property(name)
    except Exception as error:
        return "<unavailable: {}>".format(error)


def main():
    truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
    if truck_class is None:
        raise RuntimeError("Missing {}.".format(TRUCK_BP_PATH))
    truck = unreal.get_default_object(truck_class)
    components = list(truck.get_components_by_class(unreal.ActorComponent))

    print("[TruckAudit] class={}".format(truck_class.get_path_name()))
    for component in components:
        print("[TruckAudit] component={} class={}".format(component.get_name(), component.get_class().get_name()))
        if isinstance(component, unreal.SkeletalMeshComponent):
            skeletal_mesh = safe_property(component, "skeletal_mesh_asset")
            if isinstance(skeletal_mesh, str) and skeletal_mesh.startswith("<unavailable"):
                skeletal_mesh = safe_property(component, "skeletal_mesh")
            print("[TruckAudit] skeletal_mesh={}".format(skeletal_mesh))
            if not isinstance(skeletal_mesh, str):
                skeleton = safe_property(skeletal_mesh, "skeleton")
                print("[TruckAudit] skeleton={}".format(skeleton))
                print("[TruckAudit] skeletal_mesh_bone_api={}".format(
                    sorted(name for name in dir(skeletal_mesh) if "bone" in name.lower() or "skeleton" in name.lower())
                ))
                if not isinstance(skeleton, str):
                    print("[TruckAudit] skeleton_bone_api={}".format(
                        sorted(name for name in dir(skeleton) if "bone" in name.lower() or "reference" in name.lower())
                    ))
            print("[TruckAudit] physics_asset={}".format(safe_property(component, "physics_asset_override")))
            print("[TruckAudit] anim_class={}".format(safe_property(component, "anim_class")))
        if "VehicleMovement" in component.get_class().get_name():
            wheel_setups = safe_property(component, "wheel_setups")
            print("[TruckAudit] wheel_setups={}".format(wheel_setups))
            if not isinstance(wheel_setups, str):
                for index, setup in enumerate(wheel_setups):
                    print(
                        "[TruckAudit] wheel[{}] class={} bone={}".format(
                            index,
                            safe_property(setup, "wheel_class"),
                            safe_property(setup, "bone_name"),
                        )
                    )

    print("[TruckAudit] SUCCESS")


if __name__ == "__main__":
    main()
