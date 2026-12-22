# Converts gettext .po files to .qm and embeds them as :/i18n/konsolos_<lang>.qm.
# Every .po is first copied into the build tree with the Qt header field added,
# so translator tools may drop X-Qt-Contexts without breaking the build.

function(konsolos_add_translations target)
    if(NOT TARGET "${target}")
        message(WARNING "konsolos_add_translations: no such target: ${target}")
        return()
    endif()

    find_package(Qt6 QUIET COMPONENTS LinguistTools)
    if(NOT TARGET Qt6::lconvert)
        message(WARNING "Qt Linguist tools not found; translations will not be embedded and the interface stays in Turkish "
                        "(Debian: qt6-tools-dev qt6-l10n-tools)")
        return()
    endif()

    set(KONSOLOS_I18N_DIR "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../i18n"
        CACHE PATH "Folder of the translation (.po) files")
    get_filename_component(_i18n_dir "${KONSOLOS_I18N_DIR}" ABSOLUTE)
    if(NOT IS_DIRECTORY "${_i18n_dir}")
        message(WARNING "No translation folder: ${_i18n_dir}; translations will not be embedded")
        return()
    endif()

    set(_prep_script "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/KonsolosPrepPo.cmake")
    if(NOT EXISTS "${_prep_script}")
        message(FATAL_ERROR "Translation helper script not found: ${_prep_script}")
        return()
    endif()

    file(GLOB _po_files CONFIGURE_DEPENDS "${_i18n_dir}/*.po")
    if(NOT _po_files)
        return()
    endif()

    set(_qm_dir "${CMAKE_CURRENT_BINARY_DIR}/i18n")
    set(_qm_files "")
    foreach(_po IN LISTS _po_files)
        get_filename_component(_lang "${_po}" NAME_WE)
        set(_prepared_po "${_qm_dir}/${_lang}.po")
        set(_qm "${_qm_dir}/konsolos_${_lang}.qm")
        add_custom_command(
            OUTPUT "${_qm}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${_qm_dir}"
            COMMAND "${CMAKE_COMMAND}"
                    "-DIN=${_po}" "-DOUT=${_prepared_po}" -P "${_prep_script}"
            COMMAND "$<TARGET_FILE:Qt6::lconvert>"
                    -target-language "${_lang}"
                    -i "${_prepared_po}"
                    -o "${_qm}"
            DEPENDS "${_po}" "${_prep_script}"
            COMMENT "Translation: ${_lang}.po -> konsolos_${_lang}.qm"
            VERBATIM)
        list(APPEND _qm_files "${_qm}")
    endforeach()

    # Generated files must be marked so configure does not miss them.
    set_source_files_properties(${_qm_files} PROPERTIES GENERATED TRUE)

    # rcc turns the resource name into a C++ symbol; targets may contain '-'.
    string(MAKE_C_IDENTIFIER "${target}_i18n" _resource_name)
    qt_add_resources("${target}" "${_resource_name}"
        PREFIX "/i18n"
        BASE "${_qm_dir}"
        FILES ${_qm_files})
endfunction()
