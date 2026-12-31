"""Package materials for the downpour hazard.

- DA_Package_RecipientNameToy: Electronics (warning 2 s, ruined 4 s of open rain).
- New DA_Package_Documents (label "서류 · 도서", Standard rule, Paper material) and BP_Package_Documents
  (a copy of BP_DeliveryPackage using it).
- DA_Round_Test package pool gets the documents package.
Re-reads everything and only saves when it all checks out. Safe to run again.
"""
import unreal

TAG = "[PkgMaterial]"
TOY_DEF = "/Game/DA/DA_Package_RecipientNameToy"
DOC_DEF_DIR = "/Game/DA"
DOC_DEF_NAME = "DA_Package_Documents"
DOC_DEF = DOC_DEF_DIR + "/" + DOC_DEF_NAME
BASE_BP = "/Game/testBP/BP_DeliveryPackage"
DOC_BP = "/Game/testBP/BP_Package_Documents"
ROUND_DEF = "/Game/DA/DA_Round_Test"
DOC_LABEL = "서류 · 도서"


def log(message):
    unreal.log("{} {}".format(TAG, message))


def fail(message):
    raise RuntimeError("{} {}".format(TAG, message))


eal = unreal.EditorAssetLibrary

# --- toy: electronics
toy = eal.load_asset(TOY_DEF)
if toy is None:
    fail("missing " + TOY_DEF)
toy.set_editor_property("material", unreal.PackageMaterial.ELECTRONICS)
toy.set_editor_property("wet_warning_time", 2.0)
toy.set_editor_property("wet_damage_time", 4.0)

# --- documents definition
doc_def = eal.load_asset(DOC_DEF) if eal.does_asset_exist(DOC_DEF) else None
if doc_def is None:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.PackageDefinition)
    doc_def = unreal.AssetToolsHelpers.get_asset_tools().create_asset(DOC_DEF_NAME, DOC_DEF_DIR, unreal.PackageDefinition, factory)
    if doc_def is None:
        fail("could not create " + DOC_DEF)
    log("created " + DOC_DEF)
doc_def.set_editor_property("exterior_label", DOC_LABEL)
doc_def.set_editor_property("handling_rule", unreal.PackageHandlingRule.STANDARD)
doc_def.set_editor_property("material", unreal.PackageMaterial.PAPER)
doc_def.set_editor_property("wet_warning_time", 3.0)
doc_def.set_editor_property("wet_damage_time", 6.0)
doc_def.set_editor_property("fragility", unreal.PackageFragility.NORMAL)

# --- documents blueprint
if not eal.does_asset_exist(DOC_BP):
    if eal.duplicate_asset(BASE_BP, DOC_BP) is None:
        fail("could not duplicate {} to {}".format(BASE_BP, DOC_BP))
    log("created " + DOC_BP)
doc_bp = eal.load_asset(DOC_BP)
doc_class = eal.load_blueprint_class(DOC_BP)
unreal.get_default_object(doc_class).set_editor_property("package_definition", doc_def)
unreal.BlueprintEditorLibrary.compile_blueprint(doc_bp)
doc_class = eal.load_blueprint_class(DOC_BP)

# --- round pool
round_def = eal.load_asset(ROUND_DEF)
pool = list(round_def.get_editor_property("package_selection_pool"))
pool = [c for c in pool if c.get_editor_property("package_class") is None
        or c.get_editor_property("package_class").get_name() != doc_class.get_name()]
pool.append(unreal.PackageSelectionCandidate(
    package_class=doc_class,
    mandatory_weight=2.5,
    optional_weight=2.5,
    difficulty_tier=1,
    minimum_round_number=1,
    maximum_round_number=0,
    maximum_selections_per_round=2,
    rating_reward_multiplier=1.1,
))
round_def.set_editor_property("package_selection_pool", pool)

# --- verify
errors = []
if toy.get_editor_property("material") != unreal.PackageMaterial.ELECTRONICS:
    errors.append("toy material")
if doc_def.get_editor_property("material") != unreal.PackageMaterial.PAPER:
    errors.append("documents material")
if str(doc_def.get_editor_property("exterior_label")) != DOC_LABEL:
    errors.append("documents label")
if doc_def.get_editor_property("fragility") != unreal.PackageFragility.NORMAL:
    errors.append("documents fragility")
cdo_def = unreal.get_default_object(doc_class).get_editor_property("package_definition")
if cdo_def is None or cdo_def.get_path_name() != doc_def.get_path_name():
    errors.append("documents BP definition: {}".format(cdo_def))
pool_names = [c.get_editor_property("package_class").get_name() for c in round_def.get_editor_property("package_selection_pool")
              if c.get_editor_property("package_class")]
if pool_names.count(doc_class.get_name()) != 1 or len(pool_names) != 6:
    errors.append("pool: {}".format(pool_names))
if errors:
    fail("verify failed, nothing saved: " + "; ".join(errors))

for path in (TOY_DEF, DOC_DEF, DOC_BP, ROUND_DEF):
    if not eal.save_asset(path, only_if_is_dirty=False):
        fail("save failed " + path)
log("pool now: " + ", ".join(pool_names))
log("SUCCESS")
