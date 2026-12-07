project('wayview', 'c',
  version: '0.1',
  default_options: ['c_std=c11', 'warning_level=2', 'buildtype=debug'])

add_project_arguments('-DWLR_USE_UNSTABLE', '-D_POSIX_C_SOURCE=200809L', '-Wno-unused-parameter', language: 'c')
wlroots    = dependency('wlroots-0.20')
wl_server  = dependency('wayland-server')
xkbcommon  = dependency('xkbcommon')
wl_protos  = dependency('wayland-protocols')
wl_scanner = find_program('wayland-scanner')

xdg_shell_xml = wl_protos.get_variable('pkgdatadir') / 'stable/xdg-shell/xdg-shell.xml'
xdg_shell_h = custom_target('xdg-shell-protocol.h',
  input: xdg_shell_xml,
  output: 'xdg-shell-protocol.h',
  command: [wl_scanner, 'server-header', '@INPUT@', '@OUTPUT@'])

executable('wayview', ['src/main.c', xdg_shell_h],
  dependencies: [wlroots, wl_server, xkbcommon])