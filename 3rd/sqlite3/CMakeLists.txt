add_library(sqlite3 STATIC sqlite3.c)

set_target_properties(sqlite3
    PROPERTIES
    INCLUDE_DIRECTORIES ${CMAKE_SOURCE_DIR}/3rd/sqlite3
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/3rd/sqlite3
)

target_compile_definitions(sqlite3 PRIVATE
    SQLITE_ENABLE_FTS5
    SQLITE_ENABLE_JSON1
    SQLITE_ENABLE_COLUMN_METADATA
)
