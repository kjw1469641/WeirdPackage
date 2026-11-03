import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"


LOCATIONS = {
    "DriverSeat": (105.0, -48.0, 105.0),
    "PassengerSeat1": (105.0, 48.0, 105.0),
    "PassengerSeat2": (-95.0, -48.0, 100.0),
    "PassengerSeat3": (-95.0, 48.0, 100.0),
    "EntryPoint": (100.0, -155.0, 80.0),
    "ExitPoint": (100.0, -155.0, 110.0),
    "PassengerExitPoint": (100.0, 155.0, 110.0),
    "CargoExitPoint": (-400.0, 0.0, 110.0),
    "CargoRoot": (-95.0, 0.0, 75.0),
    "CameraBoom": (-20.0, 0.0, 230.0),
}


def find_component(actor, name):
    for component in actor.get_components_by_class(unreal.ActorComponent):
        if component.get_name() == name:
            return component
    raise RuntimeError("Missing component {}".format(name))


blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
if blueprint is None or truck_class is None:
    raise RuntimeError("Missing {}".format(TRUCK_BP_PATH))
truck = unreal.get_default_object(truck_class)

truck.set_editor_property("maximum_passenger_count", 3)
for component_name, location in LOCATIONS.items():
    component = find_component(truck, component_name)
    component.set_editor_property("relative_location", unreal.Vector(*location))

camera_boom = find_component(truck, "CameraBoom")
camera_boom.set_editor_property("relative_rotation", unreal.Rotator(0.0, -12.0, 0.0))
camera_boom.set_editor_property("target_arm_length", 650.0)
camera_boom.set_editor_property("use_pawn_control_rotation", True)
camera_boom.set_editor_property("enable_camera_lag", True)
camera_boom.set_editor_property("camera_lag_speed", 8.0)

unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
unreal.EditorAssetLibrary.save_asset(TRUCK_BP_PATH, only_if_is_dirty=False)

print("[TruckLayout] maximum_passenger_count=3")
for component_name in LOCATIONS:
    component = find_component(truck, component_name)
    print("[TruckLayout] {}={}".format(
        component_name, component.get_editor_property("relative_location")
    ))
print("[TruckLayout] CameraBoom rotation={} arm={}".format(
    camera_boom.get_editor_property("relative_rotation"),
    camera_boom.get_editor_property("target_arm_length"),
))
print("[TruckLayout] SUCCESS")
