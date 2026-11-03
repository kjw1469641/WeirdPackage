import unreal


CLASS_PATHS = (
    "/Script/WeirdPackage.DeliveryTruckAnimInstance",
    "/Script/WeirdPackage.DeliveryTruckFrontWheel",
    "/Script/WeirdPackage.DeliveryTruckRearWheel",
)


for class_path in CLASS_PATHS:
    loaded_class = unreal.load_class(None, class_path)
    print("[TruckNativeAudit] {}={}".format(class_path, loaded_class))
    if loaded_class is None:
        raise RuntimeError("Native class is not built: {}".format(class_path))

print("[TruckNativeAudit] SUCCESS")
