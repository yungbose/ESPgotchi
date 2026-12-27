file(GLOB srcs "${CMAKE_CURRENT_LIST_DIR}/src/*.c")
idf_component_register(SRCS ${srcs} INCLUDE_DIRS "include")
target_compile_options(${COMPONENT_LIB} PRIVATE -O3 -ffast-math -Wall -Wextra -Wno-format-truncation)
