cmake_minimum_required(VERSION 3.20)

project(onscripter_new_tests LANGUAGES C CXX)

include(CTest)

option(ONS_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(ONS_BUILD_FUZZERS "Build the libFuzzer targets" OFF)
option(ONS_REQUIRE_RTL_TESTS "Fail configuration if the Persian shaping tests are unavailable" OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

set(ONS_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(ons_test_options INTERFACE)
target_include_directories(ons_test_options INTERFACE "${ONS_SOURCE_ROOT}")

# The production configure script defines one of the platform macros consumed
# by External/Compatibility.hpp. CMake test builds must provide the same
# contract instead of relying on compiler-specific predefined macros.
if(ANDROID)
	target_compile_definitions(ons_test_options INTERFACE DROID)
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
	target_compile_definitions(ons_test_options INTERFACE IOS)
elseif(APPLE)
	target_compile_definitions(ons_test_options INTERFACE MACOSX)
elseif(WIN32)
	target_compile_definitions(ons_test_options INTERFACE WIN32)
elseif(UNIX)
	target_compile_definitions(ons_test_options INTERFACE LINUX)
else()
	message(FATAL_ERROR "Unsupported test host: ${CMAKE_SYSTEM_NAME}")
endif()

# The tests intentionally use assert() for both checks and expressions with
# side effects. Keep those checks active when validating a Release build.
if(MSVC)
	target_compile_options(ons_test_options INTERFACE /UNDEBUG)
else()
	target_compile_options(ons_test_options INTERFACE -UNDEBUG)
endif()

if(ONS_ENABLE_SANITIZERS)
	if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
		message(FATAL_ERROR "Sanitizers require Clang or GCC")
	endif()
	target_compile_options(ons_test_options INTERFACE
		-fsanitize=address,undefined
		-fno-omit-frame-pointer
	)
	target_link_options(ons_test_options INTERFACE -fsanitize=address,undefined)
endif()

function(add_ons_test target)
	add_executable(${target} ${ARGN})
	target_link_libraries(${target} PRIVATE ons_test_options)
	add_test(NAME ${target} COMMAND ${target})
endfunction()

add_ons_test(archive_parser_tests
	ArchiveParserTests.cpp
	"${ONS_SOURCE_ROOT}/Engine/Readers/ArchiveParser.cpp"
)
add_ons_test(command_line_tests
	CommandLineTests.cpp
	"${ONS_SOURCE_ROOT}/Engine/Core/CommandLine.cpp"
)
add_ons_test(serialized_data_tests SerializedDataTests.cpp)
add_ons_test(slre_tests
	SlreTests.cpp
	"${ONS_SOURCE_ROOT}/External/slre.c"
)
add_ons_test(variable_tests VariableTests.cpp)
add_ons_test(unicode_tests
	UnicodeTests.cpp
	"${ONS_SOURCE_ROOT}/Support/Unicode.cpp"
)

set(ONS_RTL_TEST_FONT "${CMAKE_CURRENT_SOURCE_DIR}/Fixtures/Vazirmatn-Regular.ttf" CACHE FILEPATH "Vazirmatn Regular fixture for Persian shaping tests")
set(ONS_RTL_TEST_DEPS "" CACHE PATH "Prefix with HarfBuzz and FriBidi for Persian shaping tests")
if(NOT ONS_RTL_TEST_FONT)
	# Existing test builds may still have the old empty cache value.
	set(ONS_RTL_TEST_FONT "${CMAKE_CURRENT_SOURCE_DIR}/Fixtures/Vazirmatn-Regular.ttf")
endif()
if(NOT EXISTS "${ONS_RTL_TEST_FONT}")
	message(FATAL_ERROR "Vazirmatn fixture not found: ${ONS_RTL_TEST_FONT}")
endif()

file(GLOB ons_dependency_prefixes "${ONS_SOURCE_ROOT}/DerivedData/*/Dependencies/onscrlib")
find_path(ONS_HARFBUZZ_INCLUDE hb.h HINTS ${ONS_RTL_TEST_DEPS} ${ons_dependency_prefixes} PATH_SUFFIXES include/harfbuzz harfbuzz)
find_path(ONS_FRIBIDI_INCLUDE fribidi.h HINTS ${ONS_RTL_TEST_DEPS} ${ons_dependency_prefixes} PATH_SUFFIXES include/fribidi fribidi)
find_library(ONS_HARFBUZZ_LIBRARY harfbuzz HINTS ${ONS_RTL_TEST_DEPS} ${ons_dependency_prefixes} PATH_SUFFIXES lib)
find_library(ONS_FRIBIDI_LIBRARY fribidi HINTS ${ONS_RTL_TEST_DEPS} ${ons_dependency_prefixes} PATH_SUFFIXES lib)
if(ONS_HARFBUZZ_INCLUDE AND ONS_FRIBIDI_INCLUDE AND ONS_HARFBUZZ_LIBRARY AND ONS_FRIBIDI_LIBRARY)
	add_executable(rtl_shaper_tests
		RtlShaperTests.cpp
		"${ONS_SOURCE_ROOT}/Engine/Components/RtlShaper.cpp"
	)
	target_include_directories(rtl_shaper_tests PRIVATE "${ONS_HARFBUZZ_INCLUDE}" "${ONS_FRIBIDI_INCLUDE}")
	target_link_libraries(rtl_shaper_tests PRIVATE ons_test_options "${ONS_HARFBUZZ_LIBRARY}" "${ONS_FRIBIDI_LIBRARY}")
	if(ONS_HARFBUZZ_LIBRARY MATCHES "/libharfbuzz\\.a$")
		get_filename_component(ons_rtl_libdir "${ONS_HARFBUZZ_LIBRARY}" DIRECTORY)
		find_library(ONS_RTL_FREETYPE freetype HINTS "${ons_rtl_libdir}" REQUIRED)
		find_library(ONS_RTL_PNG NAMES png16 png HINTS "${ons_rtl_libdir}" REQUIRED)
		find_library(ONS_RTL_ZLIB z HINTS "${ons_rtl_libdir}" REQUIRED)
		target_link_libraries(rtl_shaper_tests PRIVATE "${ONS_RTL_FREETYPE}" "${ONS_RTL_PNG}" "${ONS_RTL_ZLIB}" "${ONS_HARFBUZZ_LIBRARY}")
	endif()
	add_test(NAME rtl_shaper_tests COMMAND rtl_shaper_tests "${ONS_RTL_TEST_FONT}")
elseif(ONS_REQUIRE_RTL_TESTS OR ONS_RTL_TEST_DEPS)
	message(FATAL_ERROR "HarfBuzz and FriBidi development files are required to build rtl_shaper_tests")
else()
	message(STATUS "Persian shaping tests require HarfBuzz and FriBidi")
endif()

if(ONS_BUILD_FUZZERS)
	if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
		message(FATAL_ERROR "The fuzz targets require Clang and libFuzzer")
	endif()

	function(add_ons_fuzzer target)
		add_executable(${target} ${ARGN})
		target_link_libraries(${target} PRIVATE ons_test_options)
		target_compile_options(${target} PRIVATE -fsanitize=fuzzer)
		target_link_options(${target} PRIVATE -fsanitize=fuzzer)
	endfunction()

	add_ons_fuzzer(fuzz_archive_parser
		FuzzArchiveParser.cpp
		"${ONS_SOURCE_ROOT}/Engine/Readers/ArchiveParser.cpp"
	)
	add_ons_fuzzer(fuzz_command_line
		FuzzCommandLine.cpp
		"${ONS_SOURCE_ROOT}/Engine/Core/CommandLine.cpp"
	)
	add_ons_fuzzer(fuzz_serialized_data FuzzSerializedData.cpp)
	add_ons_fuzzer(fuzz_slre
		FuzzSlre.cpp
		"${ONS_SOURCE_ROOT}/External/slre.c"
	)
endif()
