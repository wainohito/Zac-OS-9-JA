# The live USB's window on the 12-inch MacBooks. Not installed: it goes into
# zacos9-macbook12 (scripts/build-macbook12-deb.sh), which only they have.
liveusb_exe = executable('zacos9-live-usb', 'main.cpp',
  link_with: panelkit,
  include_directories: include_directories('../panels'),
  dependencies: [shell_common_dep, platinum_dep, qt6],
)
test('live-usb', find_program('python3'),
  args: [files('../../tests/liveusb/test_window.py'), compositor_exe.full_path(), liveusb_exe, vptr_exe],
  depends: compositor_exe,
  timeout: 60)
