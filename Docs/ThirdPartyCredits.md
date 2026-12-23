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
| `Content/Audio/SW_GlassWarn`, `SW_GlassBreak` | glass break | Till Behrend | https://opengameart.org/content/glass-break | Cut, pitch and tone changed, thump added (break). **CC0 according to search results; the label on the page still has to be checked by eye** |
| `Content/Audio/SW_SodaWarn`, `SW_SodaBoom` | Soda Free Sample Pack (007, 071, 087, 094, 095) | muted.io | https://muted.io/soda | Hiss lengthened; burst layered from five recordings |
