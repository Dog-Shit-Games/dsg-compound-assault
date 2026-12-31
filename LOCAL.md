# Local Deer Isle testing

Use Windows, Python 3.12+, Steam, DayZ and all eight subscriptions in
[the load order](SERVER.md#load-order). Set `DSG_DAYZ` to the DayZ
installation and `DSG_WORKSHOP` to the `steamapps/workshop/content/221100`
folder if outside the default Steam library. Close other DayZ processes.

```powershell
python build.py
./local.ps1 Check
./local.ps1 Test
```

Test builds the unsigned ZIP, checks its manifest and stages an isolated,
silent DayZDiag server on loopback. It injects synthetic identities into
the staged mission only. It checks every kit, including full batteries,
bandages and magazines, then exercises the actual AI groups, solo
combat, timeout, conversion, cleanup and 18 deployments through wraparound.
It also checks the generated server profile, outer OpFor spawns, human play
with AI off and overlapping waves up to the live cap. The probe shortens
timers after the first opening and caps the navigation test at four bots.
Allow up to 14 minutes for the test. Only Military checks AI lane entry.
Review the reported `build/ai/` run directory for logs. A stock-map compile
failure blocks this test even before DSG loads. See [compatibility](SERVER.md#compatibility).

For manual play `./local.ps1 Play` uses the last build and launches a
windowed, silent client on the secondary display. Exit the client to close
the private server. After the first successful server start, edit
`local/play-profile/DSG-Compound-Assault.json` and restart Play to change
[wave settings](SERVER.md#server-profile). Each Play session uses fresh logs
and storage. Test always uses a clean profile.

For a separate local dedicated installation use
`./local.ps1 Start -ServerRoot <path>`, `./local.ps1 Logs` and
`./local.ps1 Stop`. Start uses `local/profile/DSG-Compound-Assault.json`
and preserves an existing mission. Reconcile it
with the latest build before testing. Never use the unsigned loopback
configuration for public hosting.
