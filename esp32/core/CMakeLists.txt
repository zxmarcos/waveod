# The portable core as an ESP-IDF component; the host tests build the same files (../tests). LZO is the pedal's.
file(GLOB CORE_SOURCES "${CMAKE_CURRENT_LIST_DIR}/*.c")
idf_component_register(SRCS ${CORE_SOURCES} "../../src/editor/lzo.c"
                       INCLUDE_DIRS "." "../../src"
                       REQUIRES lwip)
