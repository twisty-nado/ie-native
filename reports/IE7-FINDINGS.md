# IE7 native compatibility result — 29 November 2026

IE7 7.0.5730.13 opens its original tabbed IEFrame with original IEFRAME resources through the launcher's ordinary CreateProcess path. No debugger, injection, VM, historical installer execution or global COM registration is needed. Diagnostics remain on the separate Debug options page. IE6 remains available; IE8–11 remain disabled.

## Address/search layout and original taskbar icon follow-up

The unfocused address-field paint regression is now covered by `ie7-address-old-regression.txt` and `ie7-address-fixed-verification.txt`. The old binary paints white at all three sampled border locations after focus leaves the field; the fixed binary retains the system gray border and white background. The prior painting hook was installed only while fitting overflowing toolbar buttons, allowing an edit recreated after fitting to miss the hook. Installation now runs independently of resizing, covers the inner edit's focus transitions, and supplies opaque system-window backgrounds. Both focus states are pixel-checked after forced erasure/repaint at 900- and 1400-pixel window widths. `ie7-address-launcher-verification.txt` repeats these checks through the actual launcher without a debugger. The Vista SP2 build target is unchanged; Vista runtime remains untested.

The navigation rebar left the TravelBand stretchable, so modern common controls gave Back/Forward hundreds of empty pixels and squeezed the address band to its minimum. The app-local theme shim now fixes TravelBand at its native minimum width and lets the original address band consume the remaining space. Search keeps its own band and uses IE7’s built-in fallback drawing on modern hosts. The original combobox and toolbars remain in place.

The original glossy application icon is extracted directly from `runtime/ie7/iexplore.exe`, group-icon resource 7, without loading the module. It is staged as `ie7-original.ico` to bypass host resource substitutions. Both window icon sizes are set from that file. On Windows 7+, a per-window AppUserModelID and explicit icon/relaunch properties keep it separate from the host Internet Explorer taskbar identity. The property-store API is resolved dynamically, preserving Vista loading. Vista uses the normal window-icon path. See [Microsoft’s window property documentation](https://learn.microsoft.com/en-us/windows/win32/api/shellapi/nf-shellapi-shgetpropertystoreforwindow) and [taskbar icon property](https://learn.microsoft.com/en-us/windows/win32/properties/props-system-appusermodel-relaunchiconresource).

`ie7-launcher-ui-verification.txt` tests actual launcher startup without a debugger, resizes the private browser to 900 and 1400 pixels, checks non-overlapping bands, focuses and edits the search field, compares the window icon pixels with the original icon, and reads the window’s taskbar properties. The private desktop has no Explorer taskbar, so taskbar-property verification is not a screenshot of the live taskbar. The existing interactive browser was left open; updates apply to newly launched processes. `ie7-ui-update.json` records the replacement shim, original icon hash and retained previous shim.

## Evidence

- `ie7-background-verification.txt.result.json`: no debugger, visible original frame, complete document and passing HTML/JavaScript markers.
- `ie7-background-verification.txt.windows.txt`: original address/search bars, tabs, toolbars and Internet Explorer_Server; local document reports `MSIE 7.0` and `SCRIPT_MARKER_PASSED: 42`.
- `ie7-launcher-verification.txt`: the native harness starts the actual launcher on a private desktop, chooses IE7, presses its Run command and verifies the resulting browser. It checks the child in the launcher's own bounded test job. Normal interactive launch has no test job or timeout.
- `ie7-runtime-identity.json`: actual loaded paths and file versions for private IEFRAME, MSHTML, URLMON, WININET, IERTUTIL, IEPROXY 7.0.5730.13 and JScript 5.7.0.5730.
- `ie7-normal-verified.png`: PrintWindow capture of the real browser rendering the local test page.
- `background-verification.txt.result.json`: IE6 rendering/JavaScript regression check.

All tests use a separate Windows desktop that is never activated. No user input or foreground control is needed.

## Startup failures and fixes

1. **Modern shell URL parsing rejects old IE requests.** Initial traces show the original IEFRAME creating its tabbed frame, then Windows.Storage's desktop ParseDisplayName returning `0x80070057` for `about:blank`. A private IShellFolder adapter routes URL parsing to the original IE7 Internet folder. SHBindToParent recognizes its observed single-item type-0x61 URL PIDLs. Ordinary filesystem requests continue to use the host desktop folder.
2. **Tab-interface marshaling fails.** The next trace reaches `CoMarshalInterThreadInterfaceInStream` for ITabWindow `{9BAB3405-EE3F-4040-8836-25AA9C2D408E}` and returns `0x80040155` (interface not registered), followed by an orderly ExitProcess(0). The installer INF omits several tab interfaces that IEPROXY normally registers itself. `ie7_manifest.py` reads IEPROXY's GetProxyDllInfo constants and MIDL ProxyFileInfo/stub tables as PE data. The resulting private manifest has 210 COM classes and 697 interface proxy mappings. It uses one factory class per proxy DLL and external IID mappings to avoid duplicate activation-context factory entries. Neither DllRegisterServer nor setup is executed.
3. **IE7's Vista broker is absent.** With the real host-version response, HTTP startup attempts `{300165D9-44B1-4C7A-AD58-4A9E7200E2E8}` with a local-server context and fails `0x80040154`. The app-local `k7rnel32` forwarder returns XP SP3 only to the original IE7 payload, selecting its own XP implementation. The launcher and compatibility code continue to call actual host APIs and retain a Vista build target.
4. **JScript initially does not execute.** Adding the original JScript/VBScript class mappings makes JScript 5.7 load privately and the script marker pass.
5. **Refresh/stop graphics use the wrong host sprites.** Windows 10's AddressBand theme part numbering no longer matches IE7. The private UxTheme forwarder uses IE7's original fallback resource path on Windows 8+, while other classes still use host themes. Modern common controls need 68 pixels for those fallback buttons, exceeding IE7's 50-pixel allocation. A narrowly scoped address-band subclass measures the real toolbar item rectangles, extends that original control leftward and shortens the adjacent original address combobox to fit. Both original icons are visible; no graphics or browser controls are recreated. Vista/7 retain their native AddressBand theme path.
6. **Default-browser prompt blocks the initial window.** The exact original IE7 dialog resource 0x1160 is recognized by its text and returns No. Browser defaults are not changed.

## Sources and reproduction

`tools/prepare-ie7.ps1` retrieves the archived original Microsoft download, requires SHA-256 `BF5C325BBE3F4174869B2A8FF75F92833E7F7DEBE64777ED0FAF293C7725CBEF`, and checks a valid Microsoft Corporation Authenticode signature before extracting it. Source/version/signature evidence is in `ie7-provenance.json`. Originals remain in `runtime/ie7`; only the private copies are patched, with offsets and final hashes in `ie7-private-patches.json`.

The checksum and historical Microsoft download path are published in [Winetricks' IE7 preparation code](https://github.com/Winetricks/winetricks/blob/master/src/winetricks). Registration-free interface declarations follow [Microsoft's assembly manifest documentation](https://learn.microsoft.com/en-us/windows/win32/sbscs/assembly-manifests).

```powershell
powershell -NoProfile -File tools/prepare-ie7.ps1
powershell -NoProfile -File tools/build.ps1
powershell -NoProfile -File tools/test-background.ps1 -Version 7
python tools/verify_ie7_runtime.py
python tools/audit_vista.py
```

Close both browser versions before staging new builds. The preparation/build scripts are development-host tools; the browser launcher itself does not need Python or Visual Studio.

## Vista SP2 target and limits

The build remains x86, static CRT, MSVC v141, `_WIN32_WINNT=0x0600`, and OS/subsystem 6.0. The launcher manifest includes Vista. `vista-build-audit.json` records headers, imports and current file hashes. Vista SP2 is the minimum **build target**, with no actual Vista runtime test performed.

Actual runtime validation is on Windows 10 Pro x64 build 19044. Windows 7, 8.1, 11 and Vista still need runtime tests. Long-running stability, arbitrary websites, modern TLS, downloads, ActiveX and all dialogs are unverified. The host injects Windhawk mods; a stock-host comparison is still outstanding. This is a working compatibility prototype, not a general browser support claim.
