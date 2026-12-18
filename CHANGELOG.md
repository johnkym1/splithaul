# Changelog

## 0.3.36 - ETS2 compatibility and Random help, 18 December 2026

- Add exact-build ETS2 1.62.4.2 mappings for dispatch/loading, trailer detection,
  cancellation, menu detection, live traffic and pickup-marker preparation.
- Retain previous ETS2 and ATS mappings and the runtime guards against unknown
  executables, stale game state and unexpected native code.
- Add a short Random hover explanation in dual-job Options without changing
  the checkbox dimensions or selection behaviour.
- Verify native functions and reflection fields against the installed ETS2
  executable, all 15 garage signatures, and app/plugin regressions covering
  both old and new builds. Native mutations are stubbed in isolated tests;
  in-game validation remains pending.
- Bundle unchanged GT ATS Mods Pack 1.7.3 and GT ETS Mods Pack 1.7.2.
- Pass all 8 installer plugin, 13 mod installation and 57 bundle checks.
  The Random popup's visual check is pending because a desktop overlay
  prevented inspection; its control registration builds successfully.

## 0.3.35 - ATS trailer state unlock, 18 December 2026

- Update GT ATS Mods Pack to 1.7.3 with unrestricted overrides for 140 standard
  and DLC trailer definitions: 59 singles, 22 B-doubles, 21 Rocky Mountain
  doubles, 24 Turnpike doubles and 14 triples. Existing GT combinations were
  already unrestricted; missing stock overrides caused the dealer locks.
- Preserve all existing non-metadata entries, dealer choices, capacities,
  accessories, package identity and DLC mount requirements.
- Verify zero remaining country restrictions against the installed inventory
  of 562 trailer definitions. In-game garage purchase testing is pending.
- Retain ATS 1.62.3.2 plugin support and ETS2 mod 1.7.2 from 0.3.34.

## 0.3.34 - ATS compatibility test release, 18 December 2026

- Add exact-build ATS 1.62.3.2 support for dispatch, trailer detection,
  cancellation, menu detection and live traffic settings. Retain earlier
  supported executables and reject unknown builds.
- Include the local 0.3.25-0.3.33 improvements: Real Physics labels, component
  repair controls, integrated garage repairs, Shift+F9 and plan recovery,
  unquoted-profile database import, no-trailer guidance and closest-city pickup.
- Bundle GT ATS Mods Pack and GT ETS Mods Pack 1.7.2 under their existing names.
- App/plugin regressions, offline game-code comparisons, 15 garage signatures,
  8 installer plugin checks, 13 mod checks and 57 bundle checks passed.
- Published for external testing; ATS 1.62.3.2 in-game validation is pending.
  ETS2 1.62.4.2 is not supported. Future 1.62.x patches are not automatically
  accepted. Previous public releases remain available for rollback.

## 0.3.24 - Alpha release, 3 December 2026

- Rename both packs and standalone downloads to GT ATS Mods Pack and GT ETS
  Mods Pack, version 1.7.1. Preserve every gameplay definition from 1.7.0.
- Migrate old pack references in profile mod lists and save dependency metadata
  with verified backups, unchanged mod order, conflict checks and rollback.
- Preserve optional physics/traffic choices and physics restore values. Retire
  the old installed filename after the upgrade succeeds.
- Label the app, installer and release Alpha; retain the numeric updater tag.
- Automated migration, encrypted-profile-copy and physics/traffic checks pass.
  In-game driving validation remains pending.

## 0.3.23 — Optional Elisium physics, test pre-release, 3 December 2026

- Add independent ATS and ETS2 next-launch Elisium physics checkboxes with
  fixed gameplay values and no sliders. Use the matching game's original
  physics definition, with credit to FABRICA MODELORVM. Default off.
- Preserve previous profile settings, restore on disable, retain subsequent
  manual adjustments, and roll back failed transactions. Updates retain choices.
- Require the relevant game to be closed. Disable other physics mods when using
  these options. Integrated driving validation remains pending.
- Publish the accumulated local improvements since 0.3.14: C15 ACERT 625
  conversions, per-profile map databases, readable alphabetical lists, live
  ATS/ETS2 traffic density and optional heavy-cargo traffic.
- Bundle both main mods at 1.7.0, retaining their established filenames.
- App/plugin builds, physics/traffic fixture tests, UI checks, 9,218 catalog/storage
  checks and 75 installer checks passed. No driving-success claim is made.

## 0.3.14 — Route guidance and driving extras, test pre-release, 29 November 2026

- Guide multi-drop setup through pickup, final company and intermediate stops.
- Recover unavailable round trips without locking the form; auto-select a sole
  compatible return company.
- Highlight dispatch errors with red text, an attention heading and brief pulses.
- Bundle ATS mod 1.3.0 and ETS2 mod 1.3.1 with standard dual wheels, GT Eaton R5
  gearboxes and truck speed limits of 80 mph / 100 km/h respectively.
- Add R5 transmission choices for MAN Lion's Coach, Scania Touring and Volvo 9700
  from the ETS2 Coaches DLC. Retain existing truck parts and trailer resources.
- Include Trilex compatibility choices; Overfloater's separate Trilex rims mod
  remains required. Disable old separate speed-limiter mods when updating.
- Automated app, mod and installer checks passed; new wheels, bus gearboxes and
  limiter behavior still need in-game confirmation.

## 0.3.9 — Australian road trains, test pre-release, 28 November 2026

- Accept up to four cargo trailers in ATS and ETS2, excluding recognised dollies.
- Add Australian-style double/triple/quad combinations and an ETS2 red advisory
  above B-double. Keep the normal dealer and existing mod filenames.
- Bundle both mods at 1.2.1 with correctly sized chain diagrams and repaired
  ETS2 tanker lead accessory/body defaults. Food-tanker Quad selection was
  confirmed by the driver after the repair; other live testing continues.
- Include in-app update download/verification/installation, cancellation controls
  after dispatch, cancelled-versus-completed status and Convoy menu detection
  from local builds 0.3.5–0.3.8. Full live Convoy cancellation remains unverified.

## 0.3.4 — Full loads and ETS2 HCT updates, test pre-release, 26 November 2026

- Add per-profile Full trailer loads for new jobs, bounded by trailer payload
  and volume rather than country road-weight limits; retain policy at handover.
- Find a nearby pickup city compatible with the attached trailer, including
  when the nearest city only has incompatible ferry depots.
- Bundle ATS mod 1.1.5 and ETS2 mod 1.1.6. Add Schmitz, Tirsan, Schwarzmuller,
  Kogel and Krone HCT freezer choices requiring the respective DLC, and correct
  cable/hitch compatibility for the latter four brands. Keep mod names stable.
- Publish the changes from local 0.3.2/0.3.3 builds with a higher version for
  update-check testing. In-game full loading, hitch alignment and multi-drop
  driving remain to be confirmed.

## 0.3.1 - Mod Manager presentation, test pre-release, 26 November 2026

- Add the approved SplitHaul tri-axle tanker artwork to both Mod Manager entries.
- Add the plain-text GitHub website near the top of both mod descriptions.
- Bundle ATS mod 1.1.5 and ETS2 mod 1.1.3, retaining existing mod filenames,
  display names, trailer resources and owned-combination compatibility.
- No dispatch behavior changes from 0.3.0.

## 0.3.0 — SplitHaul by grumpyman, test pre-release, 26 November 2026

- Rename the app, executable, installer, shortcuts and repository to SplitHaul.
- Retain the installer identity and existing data; back up the previous app.
- Update Shift+F9 registration and the GitHub update address. Existing users
  need to download this first renamed installer manually.
- Include multi-drop cargo splitting, grouped game modes, preferred distance,
  round trips, route/cargo delivery limits and ATS/ETS2 loaded-DLC filtering.
- Include ETS2 DLC city definitions and Iceland coordinates.
- Keep GT trailer mod identifiers compatible with purchased trailers.

Complete multi-drop/round-trip driving remains unverified. Historical release
assets below retain their original filenames for traceability.

## 0.2.11 — test pre-release, 25 November 2026

- Bundle the app, ATS/ETS2 telemetry plugins and both trailer mods in one
  installer, with separate optional tasks and data-folder selection.
- Preserve mod filenames and Mod Manager names across updates. Back up replaced
  mods outside the active mod directory; retain game mods on app uninstall.
- Include ATS mod 1.1.3 and ETS2 mod 1.1.1. Add ATS long triples and three-axle
  curtainsider, fuel and reefer road trains with two-axle dollies, and ETS2
  fuel, gas and food tanker doubles. Keep dealer cards limited to new choices.
- Accept attached owned combinations up to three cargo trailers in ATS or two
  in ETS2, excluding recognised converter dollies.
- Include history browsing/export improvements, profile-data management,
  selection/UI updates and manual update checking from local 0.2.9/0.2.10 work.
- Pass 517 app checks, both plugin suites (21 combination checks each), 1,061
  catalog/storage checks, 8 installer plugin checks, 13 mod installer checks
  and 47 isolated bundle integration checks. Verify both mod archives.

Newest ATS road-train menu/visual/driving tests, real elevated installation and
second-PC acceptance remain pending. This is an unsigned test build for exact
supported game executables; trailer mods target 1.62 and require matching DLC
where applicable.

## 0.2.8 — test pre-release, 23 November 2026

- Select the sole running ATS or ETS2 game automatically when the app opens,
  when a game starts, or when Shift + F9 brings the app to the front.
- Keep the selected single or multiple job type for the current game. Switching
  from the other game starts in single mode; a loaded profile can restore its
  saved preference.
- Add a prominent in-game Shift + F9 guide to the installer and project README.
- Keep ATS and ETS2 telemetry installation checked by default in Setup.

This build is still being tested. It is unsigned and requires an exact
supported game executable. No game plugin is installed or updated by reading
this repository; the installer performs those changes after validation.
