# IE Native

A native launcher for the original Internet Explorer browsers. **IE6, IE7 and IE8 open in their original windows with their original graphics and rendering/scripting engines. No debugger is needed.** Experimental IE9 passes local Trident/Chakra rendering, navigation, tab and refresh tests; an intermittent close remains under investigation. IE10–11 are planned. No system DLL replacements or emulation are used.

The IE6 refresh crash was reproduced from saved dumps and fixed by mapping its original recalculation COM class privately. No browser engine code was changed. See [refresh crash findings](reports/REFRESH-FIX.txt) and [IE8 findings](reports/IE8-FINDINGS.txt) for evidence, reproduction and remaining limits. [RECOVERY.txt](RECOVERY.txt) preserves the earlier recovery assessment.

## Run

Download [stable r40](https://github.com/twisty-nado/ie-native/releases/tag/r40), or test the [r43 installer/updater prerelease](https://github.com/twisty-nado/ie-native/releases/tag/r43). **r40 remains the stable checkpoint**; [r42](https://github.com/twisty-nado/ie-native/releases/tag/r42) remains a separate Vista diagnostic prerelease.

r43 adds a per-user installer and uses the supplied IE icon. Automatic update checks run at most daily; **Check for updates** also lets you disable them or opt into prereleases. Stable releases are the default, downgrades are rejected, and download/install each require confirmation. Updates use HTTPS with a bundled Vista-targeted TLS client, verify the installer's SHA-256, and keep previous installed version folders for rollback. All browser runtime files remain unchanged. Actual Vista installer/updater validation is still needed; IE9's Vista blank-document issue is not claimed fixed. See [installer/update findings](reports/INSTALLER-UPDATER-R43.txt).

Use the extracted portable package's `IENative.exe`, choose Internet Explorer 6, 7, 8 or experimental 9, then **Run Internet Explorer** for that version. The original browser runs in its own window until you close it. The launcher's lifetime does not limit the browser's lifetime.

The separate **Debug options** page contains normal-launch background verification, debugger startup tracing and saved reports. Background tests use a private desktop and never switch to it or inject input.

The launcher uses native command links, UxTheme's Navigation back button, a Windows stock icon and a DWM-extended header. Its size is fixed; caption text/icon are hidden and maximizing is disabled. Enabled command links are white; disabled links retain system styling.

## Portable Vista test build

The [r42 Vista follow-up](dist/IENative-Vista-Complete-20261130-r42.zip) repairs an alpha defect in the launcher's Back-button focus drawing and adds `Collect-IE9-Vista.cmd`. The user reports IE6/7/8 working on Vista, while IE9 receives local HTML/title data but displays a blank document. The IE9 cause remains unconfirmed; the collector compares simple/compatibility/advanced pages and checks graphics components without changing settings. All 760 browser runtime files remain identical to stable r40. See [r42 findings](reports/VISTA-BACK-IE9-R42.txt).

For a fresh Vista validation, use the [r41 complete Vista test package](dist/IENative-Vista-Complete-20261130-r41.zip). It consolidates stable r40 into a clean folder with one top-level executable, a single guide, local pages and a combined 17-case test script. All 760 runtime files and the launcher match the archived r40 bytes. The combined runner and five wizard choices pass on the Windows 10 development host; Vista execution remains the next validation. See [clean-build evidence](reports/VISTA-COMPLETE-R41.txt).

**Current stable checkpoint: r40.** The user confirmed downloads work and requested preserving this release unchanged. Its ZIP and source/evidence checkpoint are retained; actual IE9 Vista validation remains outstanding. See [checkpoint status](reports/STABLE-CHECKPOINT-R40.txt).

The [r40 ZIP download fix](dist/IENative-Wizard-IE9-Test-20261130-r40.zip) fixes ordinary ZIP links such as those on `twn.moe/ienative/ienative.php` that produced no IE9 download bar. On Windows 10+, the private URLMON MIME resolver now declines the host compressed-folder shell CLSID as an inline viewer and falls through to IE9's original download interface. The actual site's r4 archive saved with matching bytes. r37/r39, original engines, both IE7 options and IE6/8 remain preserved; the new lookup override is disabled on Vista/7. See [ZIP findings and verification](reports/IE9-ZIP-DOWNLOAD-FIX-R40.txt). Extract into a fresh folder and restart IE9 from that folder.

The [r39 IE9 download test ZIP](dist/IENative-Wizard-IE9-Test-20261130-r39.zip) preserves r37 as the stable checkpoint and adds `Run-IE9-download-checks.cmd`. Original IE9 Save As, default Save, larger/repeated downloads and cancellation pass local byte verification, followed by navigation, tabs and refresh checks. Testing also reproduced a startup fault in our diagnostic callback's oversized stack frame; r39 moves its locked scratch buffers off the stack. Original browser engines, launcher, both IE7 options, IE6/8 and Vista fixes are preserved. Vista execution remains untested for this build. See [download findings and preservation evidence](reports/IE9-DOWNLOADS-R39.txt).

The [r37 wizard/IE9 follow-up ZIP](dist/IENative-Wizard-IE9-Test-20261130-r37.zip) adds **Run IE7 with Vista interface** as a second choice on IE7's wizard page, preserving the standard choice. IE9's passive recorder now catches unknown-address AV observations and keeps its callback helper loaded safely. Saved-site root/iframe refresh and cancellation tests pass, but the reported IE9 close is not confirmed fixed. Original engines, IE8 and real Vista paths remain preserved. See [r37 findings and limits](reports/WIZARD-IE9-FOLLOWUP-R37.txt).

Extract the entire [r13 test ZIP](dist/IENative-Vista-IE9-Test-20261129-r13.zip) into a new writable folder and run `IENative.exe`. The [confirmed Vista r4 baseline](dist/IENative-Vista-Test-20261129-r4.zip) remains available. `READ-ME-FIRST.txt` explains local testing. The bundled native loopback server needs no Python or installer on the target PC. Use `Start-IE9-local-pages.cmd` for the separate IE9 standards-mode fixtures.

IE8 navigation, form submission, Back/Forward, redirects, three tabs with independent navigation/closure, and repeated refreshes have local functional tests. Download cancellation passes. A user-assisted foreground Save through the original dialog saved the exact 65,536 fixture bytes on the development host. Background automation cannot satisfy the original activation guard and is reported separately. See [current Vista and Save findings](reports/VISTA-SAVE-FIX.txt) and [functional findings](reports/IE8-FUNCTIONAL.txt).

The user confirmed that r2 corrected launcher/browser glass and that r4 shows the full Back button and address bar correctly on Vista in both IE7 and IE8. Earlier packages and live runtimes are preserved. IE9 investigation uses separate files and does not replace these working runtimes.

The r13 build adds Windows 10 glass support through frame extension and opaque native text-field surfaces, with Vista behavior gated separately. The user confirmed IE8 works in r13; IE7's forced classic-looking field treatment remains unacceptable. Earlier r5–r11 variants had user-reported rendering defects despite passing local paint checks. The launcher now follows a compact Windows 7 wizard layout. See [follow-up evidence](reports/WIN10-GLASS-IE9-FOLLOWUP.txt).

The [r18 IE7 Vista experiment](dist/IENative-IE7-Vista-Experiment-20261129-r18.zip) contains unchanged r13 normal runtimes plus a separate opt-in IE7 runtime. Use `Start-IE7-Vista-experiment.cmd` only for appearance comparison at `about:blank`. The Vista version path starts and passes address focus/unfocus paint checks with field-opacity repair, but local HTTP launches exit after an unavailable COM-class request (`0x80040154`). Full Vista spoofing is **not a navigation fix** and is not enabled in the normal launcher. Real Vista behavior and IE8/IE9 runtimes are preserved. See [experiment findings](reports/IE7-VISTA-SPOOF-EXPERIMENT.txt).

The [r32 Vista-UI test](dist/IENative-IE7-Vista-UI-Test-20261129-r32.zip) repairs that COM activation with the original Vista IE7 user broker and native RPC proxy, privately staged. Run `Start-IE7-Vista-UI.cmd`. On Windows 10 this option uses **Protected Mode off**, retaining the existing XP path's normal process privileges: the full Vista low-process handoff still fails Windows 10 USER32 initialization. The UI option passes local navigation, tabs, 100 refreshes and cancellation tests; glass appearance still needs user comparison. Normal IE8/IE9 and actual Vista paths remain unchanged. See [broker repair and limits](reports/IE7-VISTA-BROKER-FIX.txt).

The [r35 native-theme comparison](dist/IENative-IE7-Native-Theme-Test-20261129-r35.zip) enables original IE7's native AddressBand/SearchBox themes on that Vista-UI path and explicitly extends its navigation-row frame. Open **`Start-IE7-Vista-UI.cmd`** to test it; the normal launcher continues to select the preserved fallback. All broker/engine components and normal browser runtimes remain byte-identical to r32. Six exact-package IE7 checks pass, but actual OpenGlass appearance still needs user confirmation. The Windows 10 Protected Mode limitation remains. See [theme findings](reports/IE7-NATIVE-THEME-R35.txt).

IE9 now has all 248 native IEProxy interface mappings, including 46 missing from the initial build, plus passive minidump capture for engine/frame access violations. The reported `twn.moe → IENative` close was not reproduced in a saved local replay. Keep `runtime/ie9-private/diagnostics` if it recurs. IE9 remains experimental; this is not a claim that the intermittent close is resolved.

## Supported target and validation

The minimum build target is **Windows Vista SP2, x86**. Our helpers use the Vista-capable v141 toolset, static runtime, `_WIN32_WINNT=0x0600`, and PE/subsystem version 6.0. Original Microsoft Vista IE9 files retain their vendor version fields, including some 6.1 headers; the package manifest records these explicitly. Header checks do not replace Vista runtime testing. IE9 may require Vista's original Platform Update.

Automated functional verification runs on Windows 10 Pro x64 build 19044. The user has also confirmed working r2 glass and address-bar layout on Vista. Comprehensive Vista functional coverage and Windows 7, 8.1 and 11 runtime validation remain outstanding. Build/preparation scripts run on a modern Windows development host, not on Vista.

## Reproduce the build

For the r43 installer, run `powershell -File tools/build_installer.ps1` on the development host with Python 3.12+, CMake, and Visual Studio 2019's v141 x86 toolset. This prepares pinned curl/mbedTLS dependencies, the CA bundle and Inno Setup 6.2.2, builds the launcher/updater, retrieves and verifies the preserved r42 runtime package if needed, then produces the setup EXE and portable ZIP under `dist/`. The existing browser preparation steps below remain available for engine work. End users need none of these development tools.

This Git repository contains source, generated export/COM metadata, preparation scripts, test pages and curated development notes. Compiled browser runtimes, downloaded dependencies, release ZIPs and raw diagnostics stay outside Git. Historical links to `dist/` and detailed run evidence refer to artifacts in the development workspace. Published downloadable builds are attached to [GitHub Releases](https://github.com/twisty-nado/ie-native/releases). Stable r40 and later Vista test build hashes are recorded in the included reports.

Requirements: Visual Studio 2019 with the **v141** C++ toolset, CMake, Windows SDK including mt.exe, Python, 7-Zip, curl and Windows PowerShell 5.1 or newer.

```powershell
powershell -NoProfile -File tools/prepare-ie6.ps1
powershell -NoProfile -File tools/prepare-graphics.ps1
powershell -NoProfile -File tools/prepare-ie7.ps1
# Optional experimental IE8 payload:
powershell -NoProfile -File tools/prepare-ie8.ps1
powershell -NoProfile -File tools/build.ps1
```

Close both browsers before full rebuilding/staging because their private DLL files are in use. For a UI-shim-only update, `python tools/update_ie7_ui.py` preserves the mapped previous DLL and installs the replacement for future launches without closing existing windows. Build outputs go to `build/Release`; prepared runtimes go to `runtime/ie6-private` and `runtime/ie7-private`.

Preparation verifies the IE6 package SHA-256 pinned by Winetricks and Microsoft's signatures on the cabinets before extraction. The graphics preparation downloads Microsoft's Windows XP KB2691442 package directly from the Update Catalog, verifies its Microsoft-published SHA-256 and Authenticode signature, then decodes the payload as data using MSPatchA. Neither historical installer is run.

The graphics source is kept locally as `shellgfx.dll` and loaded only with `LOAD_LIBRARY_AS_DATAFILE`. None of its XP shell executable code is run. This restores the original Shell32 bitmaps that modern Windows no longer supplies, including the navigation toolbar and animated Windows logo.

Original extracted IE6 binaries remain in `runtime/ie6`; only staged copies are patched. Microsoft binaries/downloads are excluded from source control. Provenance and exact hashes are recorded in `reports/cab-signatures.json`, `reports/graphics-provenance.json` and `reports/private-patches.json`.

## IE7 compatibility

IE7 uses the original Microsoft-signed XP package, version 7.0.5730.13, archived from Microsoft and checked against the Winetricks SHA-256. `tools/prepare-ie7.ps1` verifies the complete package before extracting it; setup is never executed. Source and hashes are recorded in `reports/ie7-provenance.json`.

The app-local runtime preserves IEFRAME, MSHTML, URLMON, WININET, IERTUTIL, IEPROXY, JScript 5.7 and their resources. The packaged IE7/8 Kernel32 forwarders report the real Vista version on Vista to enable the original glass/broker path; later hosts retain the working XP path. `Start-XP-fallback.cmd` selects the earlier path for comparison without persistent settings. A desktop-folder adapter routes old URL PIDLs to IE7’s own Internet folder. Registration-free COM maps original classes and interface proxies, including the tab interfaces extracted as data from IEPROXY’s MIDL tables. No global registration is performed.

On Windows 8 and later, a private UxTheme forwarder lets IE7 use its original refresh/stop fallback bitmaps because modern AddressBand parts draw different graphics. It also keeps Back/Forward at its natural width, expands the address field and uses the original search fallback. The original glossy IE7 icon is extracted as data and applied to the window and its separate taskbar identity. Other theme classes still use Windows. The identified default-browser prompt returns No without changing browser defaults.

`reports/ie7-launcher-verification.txt` records a test that presses the actual launcher commands on a private desktop, then inspects the resulting original browser process with no debugger. `reports/ie7-runtime-identity.json` verifies loaded private module paths and versions. See [reports/IE7-FINDINGS.md](reports/IE7-FINDINGS.md).

## How normal launch works

Original IE6 DLL-name references, including delayed imports and dynamic-load strings, are changed to app-local compatibility DLLs. Registration-free COM mappings are embedded in the staged original executable. No global COM registration or IFEO setting is changed. Broad `.local` redirection is disabled.

The small compatibility DLLs preserve the original export names and ordinals, forwarding ordinary calls and implementing the specific fixes discovered during tracing:

- Keep legacy SHLWAPI/WININET separate from the host's modern versions.
- Use original IE6 browser, toolbar, document, editing and scripting COM classes.
- Exclude the host's Browser Helper Objects from this experimental browser.
- Return No to the identified default-browser prompt without changing the default.
- Supply OleFlushClipboard for removed Shell32 ordinal 121.
- Adapt the observed legacy association-query buffer-length call and use modern shell association APIs.
- Supply original toolbar bitmaps from the verified data-only graphics module.

The launcher uses ordinary CreateProcess with no debug flags, process injection or automatic timeout. The prepared `runtime/ie6-private/iexplore.exe` can also be launched directly. DLL export metadata is generated from the original/system tables and written into our own compiled DLLs by `tools/patch_exports.py`; system files are never patched.

## Verification

```powershell
powershell -NoProfile -File tools/test-background.ps1
powershell -NoProfile -File tools/test-background.ps1 -BlankPage
powershell -NoProfile -File tools/test-background.ps1 -Trace
powershell -NoProfile -File tools/test-background.ps1 -Version 7
powershell -NoProfile -File tools/test-background.ps1 -Version 7 -BlankPage
python tools/verify_ie7_runtime.py
python tools/audit_vista.py
```

The default path uses **IENormalTest**, not a debugger. It starts a temporary server bound only to 127.0.0.1:18086, launches the selected IE version on a private desktop, verifies it and stops its own test process tree and server. The normal browser launched from the main launcher is not time-limited.

Verification checks `debugger_attached=false`, the original visible IEFrame and Internet Explorer_Server window, `readyState=complete`, and both HTML and JavaScript markers (`SCRIPT_MARKER_PASSED: 42`). The saved PrintWindow capture shows the restored toolbar. Port 18086 (IE6) or 18087 (IE7) must be free.

IE7 uses the `ie7-` report prefix. Trace reports have a separate `-trace` suffix. Reports include `background-verification.txt`, `.windows.txt`, `.result.json` and `.bmp`. A PNG preview is saved as `reports/ie6-normal-verified.png`. Debugger tracing uses IEProbe and is reserved for diagnostics.

```powershell
Start-Process build/Release/IENative.exe -ArgumentList '--verify-ui' -WindowStyle Hidden -Wait
Get-Content reports/launcher-check.txt
```

This checks window flags and offscreen button rendering without activation/input.

## Limits and sources

This remains an experimental compatibility port. Arbitrary websites, modern TLS, comprehensive download behavior, ActiveX, all browser dialogs and long-running stability are unverified. The validation host injects Windhawk mods; a stock-host comparison remains necessary.

See [reports/FINDINGS.md](reports/FINDINGS.md) for the investigation history. Earlier statements there about requiring a debugger are superseded by the normal-launch result.

- [IE6 archive](https://browsers.evolt.org/archive/ie/win32/6.0/ie60.exe)
- [Winetricks hash](https://github.com/Winetricks/winetricks/blob/master/src/winetricks)
- [Microsoft KB2691442 hashes](https://support.microsoft.com/en-us/servicing/os/windows/2012/07/ms12-048-vulnerability-in-windows-shell-could-allow-remote-code-execution-july-10-2012)
- [Microsoft C++ platform support](https://learn.microsoft.com/en-us/cpp/overview/supported-platforms-visual-cpp)
- [SHFlushClipboard replacement](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/legacy/bb762167(v=vs.85))
- [Original SHDOCVW classes](https://geoffchappell.com/studies/windows/ie/shdocvw/classes/index.htm)
- [Original BROWSEUI classes](https://geoffchappell.com/studies/windows/ie/browseui/classes/index.htm)
