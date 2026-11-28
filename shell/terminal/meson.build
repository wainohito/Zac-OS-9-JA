# ZacOS 9 JA: Terminal, on qtermwidget (Debian: libqtermwidget-dev).
qtermwidget = dependency('qtermwidget6')
executable('zacos9-terminal',
  'main.cpp', 'terminalwindow.cpp',
  include_directories: include_directories('../finder'),
  dependencies: [shell_common_dep, platinum_dep, qt6, qtermwidget],
  install: true,
)
