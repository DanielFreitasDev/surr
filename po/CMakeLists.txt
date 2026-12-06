# ---------------------------------------------------------------------------
# Interface translations (gettext, domain "surr").
#
# Source strings are US English, wrapped in i18n() in C++ and KI18n.i18n() in
# QML. Each po/<lang>/surr.po is compiled to
# <build>/share/locale/<lang>/LC_MESSAGES/surr.mo, the same layout the install
# uses, so InterfaceLanguage::registerCatalogs() finds the catalogs next to a
# development binary (<build>/bin/surr) as well as an installed one.
#
# Refresh po/surr.pot and merge it into every .po with tools/i18n/extract.sh.
# ---------------------------------------------------------------------------
find_program(SURR_MSGFMT msgfmt REQUIRED)

file(GLOB _surr_po_files RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/*/surr.po)
set(_surr_mo_files)
foreach(_po ${_surr_po_files})
    get_filename_component(_lang ${_po} DIRECTORY)
    set(_mo ${CMAKE_BINARY_DIR}/share/locale/${_lang}/LC_MESSAGES/surr.mo)
    add_custom_command(
        OUTPUT ${_mo}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/share/locale/${_lang}/LC_MESSAGES
        # --check fails the build on a broken placeholder or plural form.
        COMMAND ${SURR_MSGFMT} --check -o ${_mo} ${CMAKE_CURRENT_SOURCE_DIR}/${_po}
        DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${_po}
        COMMENT "Compiling translation ${_lang}")
    install(FILES ${_mo} DESTINATION ${KDE_INSTALL_LOCALEDIR}/${_lang}/LC_MESSAGES)
    list(APPEND _surr_mo_files ${_mo})
endforeach()
add_custom_target(surr_translations ALL DEPENDS ${_surr_mo_files})
