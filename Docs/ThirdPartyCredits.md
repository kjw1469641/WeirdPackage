# Third-party assets

Assets used under Creative Commons Attribution 4.0 (CC BY 4.0, https://creativecommons.org/licenses/by/4.0/).
These credits must also appear in the game's credits screen.

| Asset in project | Original work | Creator | Source | Changes |
|---|---|---|---|---|
| `Content/Vehicles/DeliveryTruck/SK_DeliveryTruck`, `SM_DeliveryTruck_CargoDoor`, `SM_DeliveryTruck_Ramp` | DELIVERY TRUCK | Jasmin Daniel | https://sketchfab.com/3d-models/delivery-truck-1d53f7fa474849db812102dfa5d070d0 | Scaled 1.25x, rigged for Chaos vehicles, rear door split out, cargo floor/partition and ramp added |
| `Content/Vehicles/DeliveryTruck/SM_DeliveryTruck_Seat`, `SM_DeliveryTruck_SteeringWheel` | MLV: Refined (Personnel Module) | Ruver | https://www.fab.com/listings/cb16ca4e-e7eb-4e7c-800c-ca2852cdae9b | One front seat and the steering wheel extracted, re-pivoted, collision added (seat), recoloured with the truck texture |

Source files and build scripts live outside the repository in `E:\ETC\delivery-truck\` (see its `ATTRIBUTION.md`).

## Fab Standard License assets

No attribution is required by the licence; listed here so their origin is known.

| Asset in project | Original work | Creator | Source | Changes |
|---|---|---|---|---|
| `Content/AdvancedGlassPack/` (+ `Content/Vehicles/DeliveryTruck/MI_DeliveryTruck_Glass`) | Advanced Glass Material Pack | UB | https://www.fab.com/listings/aa73c72c-0eb9-4745-88ff-34e82e32551d | `M_Glass_CleanMaster` set Used With Skeletal Mesh; truck window instance added |
| `Content/CozyNature/` (only `Meshes/Foliage/SM_Grass1`, `SM_Grass2` and their materials are used) | Cozy Nature – Foliage Pack | ATRV Studio | https://www.fab.com/listings/d6f25a58-a0ed-4491-be48-e764cb26cef6 | Unchanged; the neighbourhood generator plants the two grass meshes and overrides `Color_Top` / `Color_Bottom` at runtime |
| `Content/Vehicles/DeliveryTruck/SM_DeliveryTruck_Dashboard` | Car-Dash | Abhiraj Pratap Singh | https://www.fab.com/listings/0886e61f-da70-443b-9bdc-9e762fb3c7a0 | Complete half mirrored, recoloured with the truck texture (`build_delivery_truck_dashboard.py`) |

## Fonts (SIL Open Font License 1.1)

The licence lets the fonts be bundled with the game; its text must ship with them (`Docs/Licenses/`).

| Asset in project | Font | Creator | Source | Changes |
|---|---|---|---|---|
| `Content/UI/Fonts/NotoSansKR_Regular`, `NotoSansKR_Bold`, `F_NotoSansKR` | Noto Sans KR (Regular, Bold) | Google / Adobe | https://fonts.google.com/specimen/Noto+Sans+KR | Unchanged; static TTFs from the Google Fonts API, imported as font faces (paper HUD body text) |
| `Content/UI/Fonts/NanumPenScript_Regular`, `F_NanumPenScript` | Nanum Pen Script | Sandoll Communication / Naver | https://fonts.google.com/specimen/Nanum+Pen+Script | Unchanged (rating stamp on the paper HUD) |

## CC0 sound recordings

No attribution is required; listed here so their origin is known. Cut, layered and filtered by `SourceArt/sfx/make_real.py`; the box thump in them is synthesised.

| Asset in project | Original work | Creator | Source | Changes |
|---|---|---|---|---|
| `Content/Audio/SW_GlassWarn`, `SW_GlassBreak` | glass break | Till Behrend | https://opengameart.org/content/glass-break | Cut, pitch and tone changed, thump added (break). CC0 label confirmed on the page 2026-12-23 |
| `Content/Audio/SW_SodaWarn`, `SW_SodaBoom` | Soda Free Sample Pack (007, 071, 087, 094, 095) | muted.io | https://muted.io/soda | Hiss lengthened; burst layered from five recordings |

Cut and layered by `SourceArt/sfx/make_hazards.py` (all `Content/Audio/`, CC0 label confirmed on each page 2026-12-23):

| Asset in project | Original work | Creator | Source | Changes |
|---|---|---|---|---|
| `SW_DogBark` | Dog sounds (Dog Bark) | pauliuw | https://opengameart.org/content/dog-sounds | Barks cut out and lowered |
| `SW_DogGrowl`, `SW_DogBite` | Dog Growl; Dog Snarl Grunt Grumble | bonebrah; qubodup | https://opengameart.org/content/dog-growl<br>https://opengameart.org/content/dog-snarl-grunt-grumble | Pieces joined and lowered; a wood hit added to the bite |
| `SW_MowerLoop`, part of `SW_CargoDoor` | 68 Workshop Sounds | bart | https://opengameart.org/content/68-workshop-sounds | Drill looped with a blade beat; drill slowed for the cargo door motor |
| part of `SW_MowerLoop` | Generator (loop) | YCbCr | https://opengameart.org/content/generator-loop | Mixed in under the drill |
| `SW_FenceBuzz`, `SW_FenceShock` | Electricity Sound Effects | BMacZero | https://opengameart.org/content/electricity-sound-effects-0 | Single sparks repeated; thump added (shock) |
| `SW_MowerHit`, `SW_FloorCreak`, `SW_FloorFall`, `SW_CargoDoor`, `SW_DogBite` | 100 CC0 metal and wood SFX; 75 CC0 breaking / falling / hit sfx | rubberduck | https://opengameart.org/content/100-cc0-metal-and-wood-sfx<br>https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx | Lowered, layered, thump added |
| `SW_FloorFall` | 5 break, crunch impacts | Independent.nu | https://opengameart.org/content/5-break-crunch-impacts | Cut and lowered |
| `SW_TruckEngine` | racing car engine sound loops (loop_0) | domasx2 | https://opengameart.org/content/racing-car-engine-sound-loops | Lowered, looped, knock added |
| `SW_TruckDoor` | Car_door_SFX | looneybits | https://opengameart.org/content/cardoorsfx | Cut, thump added |
| `SW_RainLoop` | Rain on Window Loop; Rain in the Gutter Loop; Dripping water loop; Rain (Ambient) | alxl; Ogrebane; Independent.nu; Ove Melaa | https://opengameart.org/content/rain-on-window-loop<br>https://opengameart.org/content/rain-gutter-loop<br>https://opengameart.org/content/dripping-water-loop<br>https://opengameart.org/content/rain-ambient-not-loopable-2-versions-available | Single drops cut out and scattered over a quiet bed. The first is offered under several licences; used under CC0 |

Footsteps per floor, cut and layered by `SourceArt/sfx/make_steps.py` over a synthesised thump (all `Content/Audio/`, CC0 label confirmed on each page 2026-12-23):

| Asset in project | Original work | Creator | Source | Changes |
|---|---|---|---|---|
| `SW_StepTile_1-5`, part of `SW_StepSteel_1-5` | 50 RPG sound effects (footstep00-08) | Kenney | https://opengameart.org/content/50-rpg-sound-effects | Cut, lowered |
| `SW_StepRoad_1-5` | Footsteps Leather, Cloth, Armor (leather) | HaelDB | https://opengameart.org/content/footsteps-leather-cloth-armor | Cut, lowered. Offered under OGA-BY 3.0 or CC0; used under CC0 |
| part of `SW_StepRoad_1-5`, `SW_StepGrass_1-5` | Fantozzi's Footsteps (Grass/Sand & Stone) | Fantozzi | https://opengameart.org/content/fantozzis-footsteps-grasssand-stone | Lowered, softened |
| `SW_StepWood_1-5`, part of `SW_StepGrass_1-5` | Different steps on wood, stone, leaves, gravel and mud | TinyWorlds | https://opengameart.org/content/different-steps-on-wood-stone-leaves-gravel-and-mud | Cut, pitch changed |
| part of `SW_StepSteel_1-5` | 100 CC0 metal and wood SFX (metal_sheet) | rubberduck | https://opengameart.org/content/100-cc0-metal-and-wood-sfx | Lowered |

Broken packages, cut and layered by `SourceArt/sfx/make_breaks.py` (all `Content/Audio/`; both Freesound pages say Creative Commons 0, read 2026-12-31, downloaded by 진우):

| Asset in project | Original work | Creator | Source | Changes |
|---|---|---|---|---|
| `SW_PaperBreak`, `SW_FlowerBreak`, `SW_ToyBreak` | cardboard box drop hit handling | MadMaxSFX | https://freesound.org/people/MadMaxSFX/sounds/327992/ | Cut, lowered, evened out |
| `SW_PaperBreak`, `SW_FlowerBreak`, `SW_ToyBreak` | cardboardboxes_05 | TheWAVLab | https://freesound.org/people/TheWAVLab/sounds/215476/ | Cut, lowered |
| part of `SW_PaperBreak` | 50 RPG sound effects (bookFlip1) | Kenney | https://opengameart.org/content/50-rpg-sound-effects | Lowered |
| part of `SW_FlowerBreak` | 75 CC0 breaking / falling / hit sfx (bfh1_rock_breaking_01) | rubberduck | https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx | Lowered, bass removed |
| part of `SW_ToyBreak` | 68 Workshop Sounds (hammering on plastic) | bart | https://opengameart.org/content/68-workshop-sounds | Cut, pitch changed |
