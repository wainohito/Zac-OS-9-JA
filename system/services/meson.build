# ZacOS 9 JA: printing (CUPS) and mobile broadband modems (ModemManager) on
# and off from Printer Picker and TCP/IP: the privileged helper, and the
# polkit action and rule that let administrators at the computer use it
# without a password.
install_data('zacos9-services-helper',
  install_dir: get_option('libexecdir') / 'zacos9', install_mode: 'rwxr-xr-x')
# The unused services off on installing and upgrading: the session
# package's postinst, and the ISO's last step.
install_data('zacos9-quiet-services',
  install_dir: get_option('libexecdir') / 'zacos9', install_mode: 'rwxr-xr-x')
install_data('org.zacos9.services.policy',
  install_dir: get_option('datadir') / 'polkit-1' / 'actions')
install_data('50-zacos9-services.rules',
  install_dir: get_option('datadir') / 'polkit-1' / 'rules.d')
test('services-helper', find_program('sh'),
  args: [files('../../tests/session/test_services_helper.sh'), files('zacos9-services-helper')])
test('quiet-services', find_program('sh'),
  args: [files('../../tests/session/test_quiet_services.sh'), files('zacos9-quiet-services'),
    files('zacos9-services-helper')])
