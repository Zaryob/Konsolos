# Prepares a gettext .po file for Qt's lconvert: the copy always carries the
# Qt specific header field X-Qt-Contexts, so msgctxt values ("Context|") are
# read as Qt contexts instead of literal gettext contexts.

cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED IN OR NOT DEFINED OUT)
    message(FATAL_ERROR "KonsolosPrepPo: -DIN=<po> ve -DOUT=<po> gerekli")
endif()
if(NOT EXISTS "${IN}")
    message(FATAL_ERROR "KonsolosPrepPo: girdi yok: ${IN}")
endif()

file(READ "${IN}" _po)

# Bracket argument keeps the backslash-n of the po continuation line literal.
set(_qt_ctx [["X-Qt-Contexts: true\n"]])

set(_out "${_po}")

string(FIND "${_po}" "msgid \"\"" _msgid_pos)
if(NOT _msgid_pos EQUAL -1)
    string(SUBSTRING "${_po}" ${_msgid_pos} -1 _from_msgid)
    string(FIND "${_from_msgid}" "msgstr \"\"" _rel_msgstr)
    if(NOT _rel_msgstr EQUAL -1)
        math(EXPR _msgstr_pos "${_msgid_pos} + ${_rel_msgstr}")

        # The header entry ends at the next blank line.
        string(FIND "${_from_msgid}" "\n\n" _rel_end)
        if(_rel_end EQUAL -1)
            set(_header "${_from_msgid}")
        else()
            string(SUBSTRING "${_from_msgid}" 0 ${_rel_end} _header)
        endif()

        string(FIND "${_header}" "X-Qt-Contexts" _has_qt)
        if(_has_qt EQUAL -1)
            string(SUBSTRING "${_po}" ${_msgstr_pos} -1 _from_msgstr)
            string(FIND "${_from_msgstr}" "\n" _rel_nl)
            if(_rel_nl EQUAL -1)
                set(_out "${_po}\n${_qt_ctx}\n")
            else()
                math(EXPR _insert_at "${_msgstr_pos} + ${_rel_nl} + 1")
                string(SUBSTRING "${_po}" 0 ${_insert_at} _head)
                string(SUBSTRING "${_po}" ${_insert_at} -1 _tail)
                set(_out "${_head}${_qt_ctx}\n${_tail}")
            endif()
        endif()
    endif()
endif()

get_filename_component(_out_dir "${OUT}" DIRECTORY)
if(_out_dir)
    file(MAKE_DIRECTORY "${_out_dir}")
endif()
file(WRITE "${OUT}" "${_out}")
