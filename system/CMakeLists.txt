# Everything outside the programs themselves: scripts, units, settings, translations of the
# scripts, and what konsolos-setup needs. scripts/install.sh and the .deb both install this.
set(lib ${CMAKE_INSTALL_PREFIX}/lib)
set(share ${CMAKE_INSTALL_PREFIX}/share)
set(top ${CMAKE_SOURCE_DIR})

install(PROGRAMS
    bin/kons bin/konsolos-assistant bin/konsolos-emulator bin/konsolos-greeter-session
    bin/konsolos-keyboard bin/konsolos-session bin/konsolos-setup bin/konsolos-ssh bin/konsolos-term
    bin/konsolos-x11
    DESTINATION bin)
install(FILES lib/konsolos/i18n.sh keyboard/konsolos_link.py DESTINATION ${lib}/konsolos)
install(DIRECTORY DESTINATION ${lib}/konsolos/cores)   # libretro cores the user adds
install(PROGRAMS lib/konsolos/konsolos-package lib/konsolos/konsolos-update-check
    DESTINATION ${lib}/konsolos)

# Konsolos and what it runs on: the store does not remove these.
file(STRINGS ${top}/packaging/depends.txt packages REGEX "^[a-z0-9]")
list(JOIN packages "\n" packages)
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/protected-packages "konsolos\n${packages}\n")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${top}/packaging/depends.txt)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/protected-packages DESTINATION ${lib}/konsolos)

file(GLOB catalogues CONFIGURE_DEPENDS ${top}/i18n/cli/*.po)
install(FILES ${catalogues} DESTINATION ${share}/konsolos/i18n/cli)

# greetd reads its settings from here, so the file of the greetd package stays untouched.
install(FILES greetd/config.toml DESTINATION ${share}/konsolos RENAME greetd.toml)
install(FILES systemd/greetd.service.d/konsolos.conf
    DESTINATION ${lib}/systemd/system/greetd.service.d)
install(FILES systemd/getty@tty1.service.d/zz-konsolos.conf
    DESTINATION ${lib}/systemd/system/getty@tty1.service.d)
install(FILES systemd/user/konsolos-assistant.service DESTINATION ${lib}/systemd/user)
install(FILES systemd/user/mpd.socket.d/konsolos.conf
    DESTINATION ${lib}/systemd/user/mpd.socket.d)
install(FILES tmpfiles/konsolos.conf DESTINATION ${lib}/tmpfiles.d)
install(FILES sysctl/90-konsolos-sysrq.conf DESTINATION ${lib}/sysctl.d)
install(FILES journald/60-konsolos.conf DESTINATION ${lib}/systemd/journald.conf.d)
install(FILES portal/konsolos-portals.conf DESTINATION ${share}/xdg-desktop-portal)
install(FILES polkit/60-konsolos.rules DESTINATION ${share}/polkit-1/rules.d)
install(FILES pam.d/konsolos-lock DESTINATION /etc/pam.d)

# konsolos-setup reads these; the folders are the ones of the source tree.
install(FILES boot/cmdline.append boot/config.txt.append
    DESTINATION ${share}/konsolos/setup/system/boot)
install(FILES eglfs/eglfs-kms.json DESTINATION ${share}/konsolos/setup/system/eglfs)
install(PROGRAMS ${top}/scripts/konsolos-find-drm.sh DESTINATION ${share}/konsolos/setup/scripts)
install(DIRECTORY ${top}/plymouth/konsolos DESTINATION ${share}/konsolos/setup/plymouth)

# Only in the .deb: where new versions come from, and the timer that looks for them.
option(KONSOLOS_APT_SOURCE "Install the apt source of the Konsolos releases" OFF)
if(KONSOLOS_APT_SOURCE)
    install(FILES ${top}/packaging/konsolos.sources DESTINATION /etc/apt/sources.list.d)
    install(FILES ${top}/packaging/konsolos-archive-keyring.asc DESTINATION ${share}/keyrings)
    install(FILES systemd/konsolos-update-check.service systemd/konsolos-update-check.timer
        DESTINATION ${lib}/systemd/system)
endif()
