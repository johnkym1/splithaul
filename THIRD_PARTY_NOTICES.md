# Third-party notices

- Optional Elisium physics definitions are by **FABRICA MODELORVM**. The original
  definitions are retained byte-for-byte inside the combined mod archives,
  with credits at `splithaul_physics/CREDITS.txt`.
  [ETS2 Workshop source](https://steamcommunity.com/sharedfiles/filedetails/?id=3129467522)
  and [ATS Workshop source](https://steamcommunity.com/sharedfiles/filedetails/?id=3133108536).
  SplitHaul supplies the next-launch controls and the shared fixed gameplay
  choices; those choices are not presented as the author's ATS recommendations.

- The local map database helper includes Python and the PyInstaller bootloader,
  plus the MIT SII decoder from https://github.com/liam-dong/SII-Decrypt-cpp
  (commit `7dd74d79cc0c847be602dc6bb8309f4ecacdbd2a`).
- Its HashFS reader uses the documented layout and a Python port of the SCS
  CityHash variant from https://github.com/Wilps93/scs_tools (commit
  `e147e755778579e78f80a406a53c64515113d7a1`), derived from Google CityHash.
  The shipped notices are retained in `tools/MapCatalog-licenses.txt` and
  installed as `notices/MapCatalog-licenses.txt`. Map/mod assets and personal
  profile databases are read locally; they are not bundled in the helper.

- `dispatch_cpp/vendor/json.hpp` is nlohmann JSON by Niels Lohmann. Its MIT
  license is retained at `dispatch_cpp/vendor/LICENSE.json.MIT`.
- `native_job_bridge/vendor/scs_sdk_1_16/include/` contains SCS telemetry SDK
  headers. The SCS SDK license is retained at
  `native_job_bridge/vendor/scs_sdk_1_16/sdk_license.txt`.

SplitHaul by grumpyman is an independent project and is not endorsed by SCS
Software. Game assets and executable files are not included in this source
repository.

The optional GT trailer mod archives distributed as release assets (and inside
Setup) reference SCS game/DLC resources and include modified trailer resources.
Their manifests credit SCS Software assets. The game and any corresponding DLC
are required; the mods are not standalone replacements for the games.

The combined mod packages include the standard dual-wheel assets from the local
Dual Wheels 4.1-test package. Its retained credits identify the Wheel Std
semi-truck dual-wheel model as supplied by the purchaser under their distribution
licence, then converted, separated, reduced, scaled and configured for that patch.
The original credits are retained inside each archive at
`splithaul_components/dual_wheels/CREDITS.txt`.

Australian Trilex choices contain compatibility definitions only. The referenced
Trilex wheel models are supplied by Overfloater's separate **Trilex rims** mod,
which users must install and enable themselves. Those models are not bundled.
The game-specific GT Eaton R5 1.0 definitions retain their original part IDs and
description at `splithaul_components/eaton_r5/description.txt`.
