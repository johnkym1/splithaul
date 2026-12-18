# SplitHaul by grumpyman

A Windows dispatch app for single-player **American Truck Simulator** and
**Euro Truck Simulator 2**. Plan single, dual or multi-drop jobs with an owned
trailer combination, split the original cargo across deliveries, and keep an
exportable job history.

**[Download SplitHaul 0.3.36 ATS and ETS2 test release for Windows](https://github.com/johnkym1/splithaul/releases/download/v0.3.36/SplitHaul-Setup-0.3.36-win64.exe)**

[Release notes and SHA-256 checksum](https://github.com/johnkym1/splithaul/releases/tag/v0.3.36)

This is an unsigned Alpha pre-release. Setup bundles the app, both game plugins,
**GT ATS Mods Pack 1.7.3** and **GT ETS Mods Pack 1.7.2**. The green **Code** button
downloads source code; use the installer link to install the app.

**This release is for testing ATS 1.62.3.2 and ETS2 1.62.4.2.** Automated checks
passed; in-game validation of these new builds is pending. Close both games and
SplitHaul before installing, and select the plugin and mod tasks for the games
you use. Earlier verified builds remain supported; future 1.62.x patches still
need checking.

## New in 0.3.36

- Adds exact-build ETS2 1.62.4.2 support for dispatch/loading, attached trailer
  detection, cancellation, menu detection, live traffic and pickup markers.
- Keeps the previous supported ETS2 build and existing ATS build mappings.
- Adds a short hover explanation to **Random** in dual-job Options: it chooses
  a compatible first delivery city and company on the way to the final delivery.
- Includes the unchanged ATS 1.7.3 and ETS2 1.7.2 mod packs described below.

## New in 0.3.35

GT ATS Mods Pack 1.7.3 removes garage-state restrictions from all 140 restricted
standard ATS and installed DLC trailer definitions. This includes Insulated
Triple, Sliding Tarp R.M. Double, other multiple-trailer combinations and
restricted singles. All 697 existing non-metadata pack resources are preserved;
dealer entries, capacities, fitted parts and the mod's name remain unchanged.
DLC ownership is still required. Select the **ATS mod** task when upgrading.
Automated package coverage checks passed; in-game purchase confirmation is pending.

## Included from 0.3.34

- Adds ATS 1.62.3.2 mappings for dispatch, attached trailers, cancellation,
  menu detection and live traffic controls, retaining the runtime checks.
- Includes the local improvements since 0.3.24: garage repairs at upgraded
  owned garages, component repair controls, Shift+F9 improvements, interrupted
  delivery-plan recovery, clearer no-trailer guidance and closest pickup city
  selection with position retained while paused in the same game context.
- Includes the map database fix for unquoted profile names and the renamed
  Real Physics controls. Both bundled mod packs are version 1.7.2.

Please test connection/Shift+F9, an owned trailer combination, dispatch and
loading, cancellation while stopped in the main menu, and saved traffic
settings. Include the exact game version and any relevant game log when
reporting a problem. A complete multi-stop drive and garage service/sleep
check would also help.

## Watch the tutorial

See what SplitHaul does and how to get started in ATS and ETS2.

[![Watch the SplitHaul tutorial on YouTube](https://i.ytimg.com/vi/jhU2Sac1kc8/hqdefault.jpg)](https://www.youtube.com/watch?v=jhU2Sac1kc8)

**[Watch the full tutorial on YouTube](https://www.youtube.com/watch?v=jhU2Sac1kc8)**

## New in 0.3.24 Alpha

The packs are now **GT ATS Mods Pack** (`GT_ATS_Mods_Pack.scs`) and
**GT ETS Mods Pack** (`GT_ETS_Mods_Pack.scs`). Gameplay definitions are unchanged
from pack 1.7.0. Close both games and use the installer to upgrade: it backs up
and migrates old pack references in `profile.sii` and save `info.sii`, keeps
mod priority and optional physics/traffic choices, and retires the old filename.
Owned vehicles and `game.sii` are unchanged. If both filenames were manually
installed, move the new copy outside `mod` before running Setup so the old
pack's choices can be migrated. Standalone users must replace the old pack
and enable the new name at the same priority before loading a save.

Automated migration, rollback and encrypted-profile-copy checks passed.
This is an Alpha release; integrated driving validation remains pending.

## Physics options (introduced in 0.3.23)

Options has separate checkboxes  ATS ETS. Close the relevant game before changing
one. Each enables that game's full Physics ability to be real truck like 
with fixed gameplay settings and no sliders. Both start off.

The shared preset uses truck stability 30%, suspension stiffness 10% and cabin
stiffness 50%, plus the previously tested brake strength (stored as 0.415244).
It does not label that braking value as 40% on the current game's changed scale.
Existing local and Steam profiles receive the settings. Unticking restores
their previous values, preserving values manually changed since enabling.
New profiles can be included by toggling off/on while the game is closed.

Keep the main GT mod enabled and disable other physics mods, including the
standalone Elisium Workshop entry. The ATS and ETS2 physics definitions are
different; each checkbox uses the matching game version. Driving validation
of the integrated presets remains pending.

Also included since the last public release (0.3.14): profile-specific map
databases with an Options rebuild button; readable alphabetical selections;
optional C15 ACERT 625 engine conversions; separate live traffic-density
choices for both games; and optional heavy-cargo traffic requiring the game's
Heavy Cargo Pack. Heavy-cargo changes apply next launch. Existing road trains,
wheels, R5 transmissions and speed-limit choices are retained.

## Earlier driving and route improvements

Multi-drop setup guides you through pickup, final delivery and intermediate
stops in order. Round trips explain unavailable return-company choices without
locking the form. Dispatch errors display **ATTENTION REQUIRED** in red, with
a brief pulse followed by a steady red outline.

Both mods now include standard dual wheels and GT Eaton R5 transmissions.
ETS2 also offers R5 gearboxes for **MAN Lion's Coach, Scania Touring and Volvo
9700** (Coaches DLC required); choose the R5 under Transmission in bus customization.
Truck speed limiters are **100 km/h in ETS2** and **80 mph in ATS** when the game's
Truck speed limiter setting is enabled. Disable old separate speed-limiter mods.

**Australian Trilex choices still require Overfloater's separate Trilex rims
mod installed and enabled.** Only compatibility definitions are included.
See the [trailer mod guide](installer/TrailerMods.txt) for installation and
duplicate-mod guidance. New wheels, bus gearbox selection/driving and speed
limits still need in-game confirmation.

## Start driving

1. Install the app and select the plugins/mods for the games you use. Select
   Steam game folders for plugins and Documents game folders for mods.
2. Open **SplitHaul** once from the Start menu.
3. Start ATS or ETS2 in single player, enable the chosen GT trailer mod if
   needed, and attach an owned combination: **1–4 cargo trailers in ATS or ETS2**. Recognised dollies are excluded from that count.
4. Enter Drive and stop. **Hold Shift and tap F9** to open or focus SplitHaul.
5. Choose **Single**, **Dual** or **Multi-drop** in Options. ATS modes are grouped
   together, followed by ETS2 modes.
6. Choose pickup, compatible cargo and final delivery. For multi-drop, choose
   an available delivery count and generate stops or select them manually.
   The final destination counts as one delivery.
7. Dispatch, return to the game and follow the pickup flag. Keep SplitHaul open
   through the deliveries. Deliver normally and return to Drive stopped for
   the next loaded leg. No SDK reload or save reload is needed.

Multi-drop divides the original cargo into whole units across 3–8 deliveries,
subject to route and cargo availability. All trailers stay attached. There are
no additional pickups. Capacity comes from the complete combination reported by
the game; it is not an assumed tonnes-per-trailer allowance.

## Full trailer loads

Enable **Options > Full trailer loads** for new SplitHaul jobs to use the
attached combination's own weight and volume capacity instead of country
road-weight limits. The option is off by default and saved per profile.
Existing jobs and ordinary Cargo Market offers are unchanged. Update both
the app and the selected game plugin before using it.

For the tested fuel-double definition, diesel capacity is 60 whole units
(51 tonnes). Actual capacity depends on the attached trailer definition and
cargo; the app does not multiply a single-trailer load by trailer count.
The capacity calculation is tested; loading and driving still need in-game
verification.

## Distance, round trips and DLC

**Preferred km** is saved separately for ATS and ETS2. Set it to **0** for a direct
route, or enter up to 10000 km. **Round trip** returns to the pickup city at a
different company and needs a nonzero distance. The planner aims near the chosen
distance, allowing 20% extra, and limits deliveries to compatible itineraries
and whole cargo units. Manual routes obey the same limit.

Distances use scaled city positions, not roads or ferry links. Actual game GPS
distance can differ. If fewer than three deliveries fit, increase the distance,
change cargo/destination, or use Single/Dual.

City and depot lists automatically follow each running game's **loaded DLC**.
Start the game and load a profile to refresh them. Iceland is included for ETS2
and appears when its DLC is loaded. An unowned DLC archive in Steam does not
unlock its cities. Mod-map cities are not imported automatically.

## Trailer mods and saved data

**ATS/ETS2** "GT_ATS_Mods_Pack.scs" Mod Manager entries enabled rather than adding duplicates.
mods include Australian-style doubles, triples and quads through the normal
**Customize > Chain type** menu, where supported by the trailer family.
Freezers, curtainsiders, tippers, livestock, logging, flatbeds and compatible
tankers are included. Matching DLC remains required for branded trailers.
Dollies retain their existing axle arrangements; these are not exact Australian
manufacturer models. ETS2 displays the red advisory **over B-Double not recommended**
for combinations above a B-double. Selection diagrams are correctly sized in 1.2.1,
and tanker accessory defaults and compatibility are repaired. The driver has
confirmed the ETS2 food-tanker Quad now selects successfully; other combinations,
purchasing, driving and Australian replacement maps still need further testing.

## In-app updates and cancellation

SplitHaul 0.3.5 and later can download, verify and launch an update installer from
**Options > Check for updates**. Version 0.3.4 and earlier use the browser for
this first update. Close both games before installing updated plugins or mods.
Cancellation controls appear after dispatch, distinguish cancelled jobs from
completed jobs, and use stopped/menu checks before changing a live game job.
Convoy menu detection was updated; full live Convoy cancellation remains unverified.

Setup backs up replaced plugins and mods. Mods remain on app uninstall because
purchased trailers may depend on them. See the [driver guide](installer/DriverGuide.txt)
and [trailer mod guide](installer/TrailerMods.txt).

## Test-release limits

- Single-player only. TruckersMP is not supported.
- Plugins accept only their exact supported game executable builds. A game
  update may require a new SplitHaul build. Setup checks the game before replacing
  a plugin. Trailer mods target 1.62 and require matching DLC where applicable.
- Complete multi-drop/round-trip drives, newest ATS road-train driving and
  second-PC acceptance remain unverified. Automated and isolated installer tests
  do not establish in-game success.
- Matching interrupted delivery plans can be recovered after a game restart.
  Completing a drop while tracking was unavailable requires driver review.
- SplitHaul is independent of SCS Software and is not endorsed by SCS Software.

## Source and support

- `dispatch_cpp/`: native Windows app, catalogs, UI, history and tests.
- `dispatch_shared/`: shared protocol, launcher and game selection.
- `native_job_bridge/`: ATS and ETS2 plugin targets and tests.
- `installer/`: Inno Setup source and packaging tools.

The internal dispatch source-directory names describe their function. User data,
game executables, extracted game assets and generated catalogs are excluded from
this source repository. See [third-party notices](THIRD_PARTY_NOTICES.md).

Author: **grumpyman** · GitHub: [johnkym1](https://github.com/johnkym1)
