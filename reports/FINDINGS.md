# Native IE investigation — 29 November 2026

IE7 now also opens normally from the launcher with its original tabbed window and graphics. See [IE7-FINDINGS.md](IE7-FINDINGS.md) for the IE7-specific fixes and verification. The IE6 investigation below remains relevant to IE6.

## Latest result: normal launch and restored graphics

IE6 now starts through ordinary CreateProcess, without a debugger, remote-process patches or an automatic deadline. App-local compatibility DLLs provide the adjustments previously proved with debugger breakpoints. The launcher's main IE6 page offers Run Internet Explorer 6; background verification, tracing and reports are on a separate Debug options page.

The normal-launch verification reports `debugger_attached=false`, a visible original IEFrame, complete document state, and passing HTML/JavaScript markers. The toolbar and animated logo are restored in `ie6-normal-verified.png`. Foreground testing exercised the launcher's Run button, and the resulting original browser stayed running beyond the former test timeout. The foreground automation helper could bind the launcher but rejected IE6's registered application identity; window/document verification was therefore completed with the native harness.

### Graphics cause and fix

Original IE6 requests Shell32 bitmap resources 204, 205 and 240 that modern Shell32 no longer provides. The original NT4 shell included in the IE6 package was inspected but does not contain those resources and is not used by the final graphics path.

Microsoft's XP KB2691442 update supplies the required original XP-era resources. Its SHA-256 exactly matches Microsoft's published value `37DBD0B7BCACC3138C354350400411BF6397400369D298A0AF64FB3B1FA20329`, and Authenticode validation reports a valid Microsoft Corporation signature. The package was obtained directly from the Microsoft Update Catalog. Its delta-compressed payload was decoded using the system MSPatchA library, without running setup or the package's executables. The resulting shellgfx.dll is loaded only with LOAD_LIBRARY_AS_DATAFILE, supplying bitmap data rather than replacing or executing XP shell code. See graphics-provenance.json.

### Vista SP2 target

The launcher, diagnostic executables and compatibility DLLs are built with MSVC 19.16 (v141), a static runtime, Windows API target 0x0600, and PE/subsystem version 6.0. The launcher manifest includes Vista. The import audit is recorded in vista-build-audit.json. The new SDK's WM_DPICHANGED constant is declared locally so newer hosts can still send that optional message; no post-Vista DPI API is statically required.

This is a **Vista SP2 build target, not a Vista runtime certification**. Only Windows 10 Pro x64 build 19044 has been tested. The newer v143 toolset was replaced because Microsoft no longer supports targeting Vista with Visual Studio 2022. A stock Vista SP2 host test is still required, as are Windows 7/8.1/11 tests.

### Current architecture

The private i6shimx/ole6x/u6er32/i6shell DLLs preserve export tables and forward unmodified behavior. Their small wrappers isolate host BHOs, decline the default-browser prompt, provide OleFlushClipboard, adapt the observed association length argument and redirect graphics loads. Private i6winet and i6lwapi retain the legacy implementations. Normal launch does not require IEProbe. The diagnostic --compat breakpoint path remains available for investigation but is not the main launcher path.

The historical sections below describe earlier states and are superseded where they say that a debugger is required or toolbar graphics are missing.

## Updated result: original window and HTML/JavaScript verified

The original IE6 browser now opens on a private desktop under IEProbe's `--compat` mode. `trace-association-length.txt.windows.txt` and the reproducible `background-verification.txt.windows.txt` record a visible IEFrame, address bar, status bar reading Done, and an Internet Explorer_Server document. Its real document object reports readyState=complete and contains both `LOCAL_PAGE_MARKER_6_2600` and `SCRIPT_MARKER_PASSED: 42`. The test is served only from loopback. `ie6-native-verified.png` is a PrintWindow capture of this original browser, not a recreation.

Actual loaded module paths establish MSHTML/SHDOCVW/BROWSEUI 6.0.2600.0, private WININET 6.0.2600.0, JScript 5.6.0.6626 and MSHTMLED 6.0.2600.0. Modern system WININET can coexist with the private renamed version. The browser is intentionally stopped at the test deadline; verification is based on its window and document, not its exit code.

### Why the executable exited

The new entry/return tracer observes delayed COM calls directly in COMBASE. In `trace-exit.txt`, the original IE6 SHDOCVW calls CreateWindowExW for class IEFrame. During creation, CoCreateInstance requests CBaseBrowser `{A5E46E3A-8849-11D1-9D8C-00C04FC99D61}` and receives `0x80040154` (class not registered). CreateWindowExW returns null. IEWinMain then calls ExitProcess(0). The zero exit was a failed window initialization, not success.

Embedding registration-free COM mappings in the private executable resolves CBaseBrowser to original SHDOCVW and the menu/address/toolbar objects to original BROWSEUI. Additional mappings select original MSHTML, JScript and MSHTMLED instead of host IE11 implementations. No global COM registration is changed.

### Further barriers resolved

- The host's Edge redirection and managed Browser Helper Objects were loaded into IE6. The compatibility test excludes only registered host BHO classes in its child process.
- A hidden IEFrame was blocked by the original default-browser dialog. The identified SHDOCLC dialog resource `0x1160` returns IDNO in the runner; the default browser is not changed.
- Local-file navigation reached removed Shell32 ordinal 121. The compatibility resolver supplies OleFlushClipboard, the replacement documented by Microsoft. This does not yet establish local-file browsing compatibility.
- Private WININET now has the distinct name `i6winet.dll`, avoiding legacy/modern module-name collisions.
- A subsequent access violation in Windows.Storage was traced through the old association-query helper. The original BROWSEUI call path passes scalar 260 as the last AssocQueryStringByKeyW argument; the modern implementation dereferences that argument as a length pointer. The runner uses the corresponding modern association helpers and adapts that observed scalar-length path using a private DWORD slot. This is an experimental compatibility adapter, not a claim about every historical call signature.
- Using modern JScript/MSHTMLED with old MSHTML produced a script error. Private mappings to cabinet-extracted JScript 5.6 and MSHTMLED 6, together with the association adjustment, allow the local script to finish and the page to reach complete.

### Scope and remaining work

The verified path currently requires the debugger-based compatibility runner. The launcher now invokes that working configuration as a background test. It does not provide an unrestricted foreground IE6 session yet. Some original toolbar images are missing. Menus, navigation, downloads, ActiveX, persistence, arbitrary websites, modern TLS and long-running stability remain unverified. Windows 8.1 and Windows 11 have not been tested.

All experiments in this continuation used a private desktop that was never switched to. No user desktop activation, keyboard/mouse input, default-browser change, system DLL replacement or global registration was performed. The earlier experiments below are retained as history; their statements that no browser window had been verified are superseded by this result.

References: [Microsoft SHFlushClipboard replacement](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/legacy/bb762167(v=vs.85)), [original SHDOCVW classes](https://geoffchappell.com/studies/windows/ie/shdocvw/classes/index.htm), [original BROWSEUI classes](https://geoffchappell.com/studies/windows/ie/browseui/classes/index.htm).

## Launcher appearance and window controls

Built as x86 native Win32 C++ using Visual Studio 2022, static runtime, common-controls v6, UxTheme and DWM. The updated launcher has no caption icon or text, no sizing frame, and no maximize button. Minimize and close remain native. Enabled command links use the white system window background; disabled command links retain the system appearance. The internal header uses buffered painting so its text remains visible in the DWM-extended area.

`launcher-check.txt` records four passing background checks: fixed-size/maximize flags, absent caption text/icons, white background brush, and an actual offscreen enabled-button background pixel of `0xffffff`. These checks create a hidden window and do not activate it or inject input. Visual hover/focus states and Windows 8.1/11 have not been checked after this revision.

## Source authenticity

The 80,472,659-byte IE6 RTM full package was downloaded from Internet Archive's evolt browser collection. Its SHA-256 exactly matches the hash in Winetricks `load_ie6`:

`e34e0557d939e7e83185f5354403df99c92a3f3ff80f5ee0c75f6843eaa6efb2`

All four IEW2K cabinet Authenticode signatures validated as Microsoft Corporation. Details and cabinet hashes are in `cab-signatures.json`. Files were extracted using 7-Zip; no historical installer or registration command was run. This is version **6.0.2600.0**, not IE6 SP1. Individual extracted files need not carry embedded signatures because the cabinets are signed.

## Unmodified executable: startup failure

Host: Windows 10 Pro x64, build 19044. The original x86 `iexplore.exe` loads private IE6 `shdocvw.dll`, but Windows selects modern system SHLWAPI despite an adjacent legacy copy. Multiple imported ordinal exports forward to modern `SHUNIMPL.dll`. Loader snaps identify SHUNIMPL's `DLL_PROCESS_ATTACH` as the failing initialization routine. The process exits with `0xc0000142` before a browser page is established.

Evidence: `startup-baseline.txt`, `startup-loader-snaps.txt`, `dependencies.json`.

Examples of modern SHLWAPI forwarding: IE6's executable imports ordinals 241/243, which map to `SHUNIMPL.#142` / `SHUNIMPL.#144` on this host. Private IE6 SHDOCVW also depends on many legacy SHLWAPI ordinals. The static audit records the full lists.

## Private SHLWAPI experiment

`stage_private.py` creates a separate working copy and rewrites static SHLWAPI import names to `i6lwapi.dll`. The legacy DLL is copied under that private name. Source binaries are retained and each patch offset/hash is recorded in `private-patches.json`.

Without active `.local` redirection, the final background trace loads original version 6.0.2600.0 SHDOCVW and BROWSEUI, then the original process exits with code 0. It does not load MSHTML in the recorded run. Therefore **a native IE6 browser window and page rendering are not established**. A zero exit is not treated as success.

Evidence: `startup-private-final.txt`. This was run on a private desktop, never displayed or switched to. No mouse/keyboard input was sent.

## Broad DLL redirection and COM trace experiments

An adjacent `iexplore.exe.local` did not resolve the initial modern-SHLWAPI startup issue. Combining broad `.local` redirection with the private-name experiment can make modern shell components load incompatible legacy SHLWAPI and common-controls copies. A later trace records an access violation inside the legacy SHLWAPI image. The active private experiment has its `.local` file renamed to `.local.disabled`.

A diagnostic OLE32 forwarding DLL was also built to log COM activation. Its optional import patching only covers static imports; core SHDOCVW uses delayed imports, so this experiment has not yet produced useful COM call evidence. It is not enabled by default. The access violation seen during that experiment also occurs without the OLE32 import patch when broad `.local` redirection is active, so it is not sufficient evidence that the COM tracer caused the crash.

Evidence: `startup-local-redirection.txt`, `startup-com-trace.txt`, `startup-current.txt`. Retained for comparison; they are not the active configuration.

## What remains

The next technical step is to trace delayed COM activation and the original browser's exit path. This should determine whether browser class creation or modern shell integration prevents window creation. Private class factories or registration-free COM activation can then be evaluated against the actual failure, without replacing system DLLs or changing global COM registration. Dynamic loads and delay imports also need selective isolation rather than broad `.local` redirection.

No Windows 8.1/11 compatibility claim is made yet. The current host injects Windhawk and two mods into the browser process, as shown in the trace. Their influence is unmeasured; no host settings were changed to disable them. A stock-host comparison is still required.

## Diagnostic boundaries

IEProbe uses a bounded child job and a private desktop to keep experiments out of the user's display/input session. This is not a security sandbox or network isolation. All navigation attempts here use `about:blank`. No system DLLs were replaced, no global COM registration was performed, and no OS settings were changed for the investigation.
