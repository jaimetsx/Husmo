# Fails when a Qt .ts file still has untranslated texts.
# Usage: cmake -DTS_FILE=<file.ts> -P CheckTranslations.cmake
if(NOT EXISTS "${TS_FILE}")
    message(FATAL_ERROR "Translation file not found: ${TS_FILE}")
endif()
file(STRINGS "${TS_FILE}" unfinished REGEX "type=\"unfinished\"")
list(LENGTH unfinished count)
if(count GREATER 0)
    message(FATAL_ERROR "${TS_FILE} has ${count} untranslated text(s). "
                        "Open it with Qt Linguist and translate them.")
endif()
message(STATUS "${TS_FILE}: every text is translated")
