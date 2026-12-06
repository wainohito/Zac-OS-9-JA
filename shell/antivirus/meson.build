# The virus check (ClamAV): the Downloads watch, the Scan and Quarantine
# windows; the Security control panel turns it on (system/antivirus).
executable('zacos9-antivirus',
  'main.cpp', 'avcore.cpp', 'avwindows.cpp',
  dependencies: [shell_common_dep, platinum_dep, qt6],
  install: true,
)
# Its name in the menu bar (the windows' app id).
install_data('zacos9-antivirus.desktop', install_dir: get_option('datadir') / 'applications')
# ZacOS 9 JA: the Virus Check's icon in the Applications folder, a red
# shield beside WhiteGate's green one (tools/icons/make_security_icons.py).
foreach size : [16, 22, 24, 32, 48, 64, 128, 256]
  install_data('icons/zacos9-antivirus-@0@.png'.format(size),
    rename: 'zacos9-antivirus.png',
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / '@0@x@0@'.format(size) / 'apps')
endforeach
# The watch starts at login, and does nothing unless the check is on.
install_data('zacos9-antivirus-watch.desktop',
  install_dir: get_option('sysconfdir') / 'xdg' / 'autostart')
test('antivirus-core',
  executable('test-antivirus-core', '../../tests/antivirus/test_avcore.cpp', 'avcore.cpp',
    include_directories: include_directories('.'),
    dependencies: [shell_common_dep, platinum_dep, qt6],
    build_by_default: false,
  ),
)
