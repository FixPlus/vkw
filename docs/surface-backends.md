# Surface backends

Linux defaults to both Xlib and XCB. Choose `-DVKW_ENABLE_XLIB=ON/OFF` and
`-DVKW_ENABLE_XCB=ON/OFF` when configuring vkw. Both enabled exposes both
constructors; XCB uses `xcb_connection_t*`/`xcb_window_t`, Xlib uses
`Display*`/`Window`. The installed target exports only enabled definitions and
link dependencies; consumers should not add platform definitions themselves.
The package variables `vkw_XLIB_ENABLED` and `vkw_XCB_ENABLED` report its choices.

Turning both off is a supported headless configuration: buffers, images,
offscreen pipelines and compute remain available, with no native surface
constructors or Xlib/XCB target dependencies. Raw surface-handle adoption still
requires the appropriate enabled Vulkan extension. Windows uses its separate
Win32 backend. `VKW_ENABLE_WAYLAND=ON` fails configuration with a diagnostic;
Wayland has no supported dependency/verification path yet.

Nix overrides are `enableXlib` and `enableXcb`. Flake checks compile build-tree
and installed APIs for Xlib-only, XCB-only, both and headless. Enabled native
constructor calls are compiled with the target's exported native types.
Headless SwiftShader tests do not verify a display, window-system connection,
swapchain presentation, or hardware graphics integration.
