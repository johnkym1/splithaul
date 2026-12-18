# Service At Garage in SplitHaul

Upstream: https://github.com/PicSoul/service-at-garage
Commit: `7c62cdfe48d3ccb245b8523f8770c088f94d2e3b` (version 1.3.0).
MinHook: `8af6b4acae5a9388fd742b56fa79ece89d96f823`.

Copyright (c) 2026 PicSoul. MIT licence retained in LICENSE. Dependency
copyrights and licences are retained in THIRD_PARTY_NOTICES.md and MinHook's
LICENSE.txt. Both licence files are shipped in the installer notices folder.

The upstream sources are retained unchanged. Its standalone main.cpp is not
built. SplitHaul's garage_repairs.cpp supplies initialization, hook lifecycle
and callback forwarding inside the existing GT_Telemetry.dll. The existing
DLL verifies the game executable SHA-256 before initializing this component;
the component additionally resolves the upstream code signatures. No INI
signature overrides or automatic signature repair tool are used.

SplitHaul enables repairs by default only in fully upgraded garages the player
owns. ATS and ETS2 have independent next-launch switches in Options, stored
in their existing LocalAppData IPC folders as garage_repairs.ini. Upstream
car_fuel and sleep_ignore_trailer are both disabled. Trigger scanning is
required; there is no fallback to weaker bay detection if its signatures fail.
The standalone service_at_garage.dll, if present under its usual filename,
causes this integrated feature to stay inactive to avoid double hooks.

The game's own service UI handles pricing and repairs. Sleeping returns after
service or after ten seconds. Leave and re-enter the bay for another repair.
The module does not register duplicate SDK events or placement callbacks.
Pause events release the service icon using the upstream lifecycle.

Tests: native_job_bridge/test_garage_repairs.cmd. These cover installed-game
signatures and simulated bay behaviour. Real driving, icon placement and
service/sleep interaction still require an in-game test in each game.
