cmake_minimum_required(VERSION 3.21)
# release_version.txt is shared by the programs and packaging scripts.
file(READ "${CMAKE_CURRENT_LIST_DIR}/release_version.txt" _cxpkg_release_version)
# Match the entire raw file before trimming, so scripts reading its first line
# see the same version. Components use canonical decimal spelling.
if(NOT "${_cxpkg_release_version}" MATCHES "^(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)(\r?\n)?$")
    message(FATAL_ERROR "release_version.txt must contain only MAJOR.MINOR.PATCH with an optional final newline and no leading zeros")
endif()
string(STRIP "${_cxpkg_release_version}" _cxpkg_release_version)

project(CXMachOViewer VERSION ${_cxpkg_release_version} DESCRIPTION "Mach-O (macOS/iOS executable) viewer: console, terminal and native GUI" LANGUAGES C)

include(CTest)
include(GNUInstallDirs)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

option(CXMACHOVIEWER_BUILD_CONSOLE "Build the console viewer" ON)
option(CXMACHOVIEWER_BUILD_TUI "Build the terminal viewer" ON)
option(CXMACHOVIEWER_BUILD_GUI "Build the native desktop viewer" ON)
if(NOT CXMACHOVIEWER_BUILD_CONSOLE AND NOT CXMACHOVIEWER_BUILD_TUI AND NOT CXMACHOVIEWER_BUILD_GUI)
    message(FATAL_ERROR "Enable at least one CXMachOViewer frontend")
endif()

set(_cxmacho_dependencies "${CMAKE_CURRENT_SOURCE_DIR}/../_mylibs")
if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/dep")
    set(_cxmacho_dependencies "${CMAKE_CURRENT_SOURCE_DIR}/dep")
endif()
set(XXFORMATVIEWER_SOURCE_DIR "${_cxmacho_dependencies}/xxformatviewer" CACHE PATH "xxformatviewer checkout")

# xxformatviewer brings xxfclib (with cdisasm), xxdatastructs, xxdemangle and,
# for the TUI/GUI, xxwidgets from the sibling checkouts.
if(NOT TARGET xxformatviewer::xxformatviewer)
    function(cxmachoviewer_add_formatviewer)
        set(XXFORMATVIEWER_BUILD_UI OFF)
        if(CXMACHOVIEWER_BUILD_TUI OR CXMACHOVIEWER_BUILD_GUI)
            set(XXFORMATVIEWER_BUILD_UI ON)
        endif()
        set(XXFORMATVIEWER_BUILD_TESTS ${BUILD_TESTING})
        foreach(_lib xxfclib xxdatastructs xxdemangle cdisasm xxwidgets)
            string(TOUPPER ${_lib} _upper)
            if(NOT DEFINED XXFORMATVIEWER_${_upper}_DIR)
                set(XXFORMATVIEWER_${_upper}_DIR "${_cxmacho_dependencies}/${_lib}")
            endif()
        endforeach()
        if(XXFORMATVIEWER_BUILD_UI AND NOT CXMACHOVIEWER_BUILD_GUI)
            # TUI only: no native backend (its CMake 3.20 cache semantics can remove a normal binding).
            if(DEFINED CACHE{XXWIDGETS_NATIVE_BACKEND})
                set(_saved_backend "$CACHE{XXWIDGETS_NATIVE_BACKEND}")
                set(_had_backend ON)
            endif()
            set(XXWIDGETS_NATIVE_BACKEND none CACHE STRING "Native xxwidgets backend" FORCE)
        elseif(CXMACHOVIEWER_BUILD_GUI AND XXWIDGETS_NATIVE_BACKEND STREQUAL "none")
            message(FATAL_ERROR "CXMACHOVIEWER_BUILD_GUI needs a native xxwidgets backend")
        endif()
        add_subdirectory("${XXFORMATVIEWER_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/deps/xxformatviewer")
        if(XXFORMATVIEWER_BUILD_UI AND NOT CXMACHOVIEWER_BUILD_GUI)
            if(_had_backend)
                set(XXWIDGETS_NATIVE_BACKEND "${_saved_backend}" CACHE STRING "Native xxwidgets backend" FORCE)
            else()
                unset(XXWIDGETS_NATIVE_BACKEND CACHE)
            endif()
        endif()
    endfunction()
    cxmachoviewer_add_formatviewer()
endif()

function(cxmachoviewer_configure target)
    target_compile_features(${target} PRIVATE c_std_11)
    target_compile_definitions(${target} PRIVATE CXMACHOVIEWER_VERSION="${PROJECT_VERSION}")
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
        target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
        target_compile_definitions(${target} PRIVATE _FILE_OFFSET_BITS=64)
    endif()
endfunction()

add_library(cxmachoviewer_app STATIC src/app.c src/app.h)
target_include_directories(cxmachoviewer_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(cxmachoviewer_app PUBLIC xxformatviewer::xxformatviewer)
cxmachoviewer_configure(cxmachoviewer_app)

set(_cxmacho_frontends)
if(CXMACHOVIEWER_BUILD_CONSOLE)
    add_executable(CXMachOViewer src/cli.c)
    set_target_properties(CXMachOViewer PROPERTIES OUTPUT_NAME cxmachoviewer)
    target_link_libraries(CXMachOViewer PRIVATE cxmachoviewer_app)
    cxmachoviewer_configure(CXMachOViewer)
    list(APPEND _cxmacho_frontends CXMachOViewer)
endif()
if(CXMACHOVIEWER_BUILD_TUI)
    add_executable(CXMachOViewerTUI src/tui.c)
    set_target_properties(CXMachOViewerTUI PROPERTIES OUTPUT_NAME cxmachoviewer-tui)
    target_link_libraries(CXMachOViewerTUI PRIVATE cxmachoviewer_app xxformatviewer::xxformatviewer_ui)
    cxmachoviewer_configure(CXMachOViewerTUI)
    list(APPEND _cxmacho_frontends CXMachOViewerTUI)
endif()
if(CXMACHOVIEWER_BUILD_GUI)
    add_executable(CXMachOViewerGUI WIN32 MACOSX_BUNDLE src/gui.c)
    set_target_properties(CXMachOViewerGUI PROPERTIES
        OUTPUT_NAME cxmachoviewer-gui
        MACOSX_BUNDLE_BUNDLE_NAME CXMachOViewer
        MACOSX_BUNDLE_GUI_IDENTIFIER org.horsicq.CXMachOViewer
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
    target_link_libraries(CXMachOViewerGUI PRIVATE cxmachoviewer_app xxformatviewer::xxformatviewer_ui)
    if(WIN32 AND NOT MSVC)
        target_link_options(CXMachOViewerGUI PRIVATE -municode) # wWinMain
    endif()
    cxmachoviewer_configure(CXMachOViewerGUI)
    list(APPEND _cxmacho_frontends CXMachOViewerGUI)
endif()

include(packaging/icons.cmake)

install(TARGETS ${_cxmacho_frontends}
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    BUNDLE DESTINATION .)
install(FILES README.md LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/doc/CXMachOViewer")
foreach(_lib xxformatviewer xxfclib xxdatastructs xxdemangle cdisasm xxwidgets)
    string(TOUPPER "${_lib}" _upper)
    if(_lib STREQUAL "xxformatviewer")
        set(_cxpkg_license_dir "${XXFORMATVIEWER_SOURCE_DIR}")
    elseif(DEFINED XXFORMATVIEWER_${_upper}_DIR)
        set(_cxpkg_license_dir "${XXFORMATVIEWER_${_upper}_DIR}")
    else()
        set(_cxpkg_license_dir "${_cxmacho_dependencies}/${_lib}")
    endif()
    if(EXISTS "${_cxpkg_license_dir}/LICENSE")
        install(FILES "${_cxpkg_license_dir}/LICENSE"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/CXMachOViewer/licenses" RENAME ${_lib}-LICENSE)
    endif()
endforeach()
unset(_cxpkg_license_dir)

if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/private_tests/test_core.c")
    # Real Mach-O files only (no synthetic files): zig-built test programs,
    # see README "Tests" and CXMACHOVIEWER_TESTFILES_DIR/build_testfiles.py.
    set(CXMACHOVIEWER_TESTFILES_DIR "F:/ownCloud_build/CXMachOViewer/testfiles/bin"
        CACHE PATH "Folder of the zig-built Mach-O test files")
    set(_cxmacho_default_files)
    foreach(_name hello_x86_64 hello_arm64 hello_x86_64_stripped hello_x86_64.o hello_arm64.o libmachotest_x86_64.dylib
            libmachotest_arm64.dylib client_x86_64 cxx_x86_64 cxx_arm64 hello_universal libmachotest_universal.dylib hello_universal64)
        list(APPEND _cxmacho_default_files "${CXMACHOVIEWER_TESTFILES_DIR}/${_name}")
    endforeach()
    set(CXMACHOVIEWER_TEST_FILES ${_cxmacho_default_files}
        CACHE STRING "Mach-O files the tests open (thin x86_64/arm64 executables, objects, dylibs, C++ with exceptions, universal files)")
    set(CXMACHOVIEWER_PYTHON "C:/Python313/python.exe" CACHE FILEPATH "Python for the console and GUI test scripts")
    if(NOT EXISTS "${CXMACHOVIEWER_PYTHON}")
        find_package(Python3 COMPONENTS Interpreter QUIET)
        if(Python3_Interpreter_FOUND)
            set(CXMACHOVIEWER_PYTHON "${Python3_EXECUTABLE}" CACHE FILEPATH "" FORCE)
        endif()
    endif()
    set(_cxmacho_work "${CMAKE_BINARY_DIR}/tests")
    file(MAKE_DIRECTORY "${_cxmacho_work}")
    add_executable(cxmachoviewer_core_tests private_tests/test_core.c)
    target_link_libraries(cxmachoviewer_core_tests PRIVATE cxmachoviewer_app)
    cxmachoviewer_configure(cxmachoviewer_core_tests)
    add_test(NAME cxmachoviewer.core COMMAND cxmachoviewer_core_tests "${_cxmacho_work}/core" ${CXMACHOVIEWER_TEST_FILES})
    set_tests_properties(cxmachoviewer.core PROPERTIES TIMEOUT 900)
    if(CXMACHOVIEWER_BUILD_CONSOLE)
        add_test(NAME cxmachoviewer.help COMMAND CXMachOViewer --help)
        set_tests_properties(cxmachoviewer.help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: cxmachoviewer")
        add_test(NAME cxmachoviewer.version COMMAND CXMachOViewer --version)
        set_tests_properties(cxmachoviewer.version PROPERTIES PASS_REGULAR_EXPRESSION "CXMachOViewer ${PROJECT_VERSION}")
        add_test(NAME cxmachoviewer.usage COMMAND CXMachOViewer --no-such-option)
        set_tests_properties(cxmachoviewer.usage PROPERTIES WILL_FAIL ON)
        if(EXISTS "${CXMACHOVIEWER_PYTHON}")
            add_test(NAME cxmachoviewer.cli COMMAND "${CXMACHOVIEWER_PYTHON}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/private_tests/cli.py"
                "$<TARGET_FILE:CXMachOViewer>" "${_cxmacho_work}/cli" ${CXMACHOVIEWER_TEST_FILES})
            set_tests_properties(cxmachoviewer.cli PROPERTIES TIMEOUT 900)
            # Markdown tables of every page (--all) against --all --json / --list --json,
            # exit codes, truncated and damaged copies.
            add_test(NAME cxmachoviewer.tables COMMAND "${CXMACHOVIEWER_PYTHON}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/private_tests/tables.py"
                "$<TARGET_FILE:CXMachOViewer>" "${_cxmacho_work}/tables" ${CXMACHOVIEWER_TEST_FILES})
            set_tests_properties(cxmachoviewer.tables PROPERTIES TIMEOUT 1800)
        endif()
    endif()
    if(CXMACHOVIEWER_BUILD_TUI)
        add_test(NAME cxmachoviewer.tui.version COMMAND CXMachOViewerTUI --version)
        set_tests_properties(cxmachoviewer.tui.version PROPERTIES PASS_REGULAR_EXPRESSION "cxmachoviewer-tui ${PROJECT_VERSION}")
    endif()
    # The terminal viewer needs a real terminal; it shares the window code
    # with the GUI, which the smoke test drives hidden.
    if(CXMACHOVIEWER_BUILD_GUI AND (APPLE OR WIN32 OR DEFINED ENV{DISPLAY}) AND EXISTS "${CXMACHOVIEWER_PYTHON}")
        add_test(NAME cxmachoviewer.gui COMMAND "${CXMACHOVIEWER_PYTHON}" -I -B "${CMAKE_CURRENT_SOURCE_DIR}/private_tests/gui.py"
            "$<TARGET_FILE:CXMachOViewerGUI>" "${_cxmacho_work}/gui" ${CXMACHOVIEWER_TEST_FILES})
        set_tests_properties(cxmachoviewer.gui PROPERTIES TIMEOUT 1200)
    endif()
    # Optional per-widget GUI tests (hex, disasm, memory map, entropy).
    include("${CMAKE_CURRENT_SOURCE_DIR}/private_tests/gui_tests.cmake" OPTIONAL)
endif()

if(DEFINED XXFORMATVIEWER_XXFCLIB_DIR)
    set(_cxpkg_xxfclib_dir "${XXFORMATVIEWER_XXFCLIB_DIR}")
else()
    set(_cxpkg_xxfclib_dir "${_cxmacho_dependencies}/xxfclib")
endif()
# Embedded format support retains these upstream notices.
foreach(_cxpkg_notice IN ITEMS LICENSE.UNICODE LICENSE.YARA-X)
    if(EXISTS "${_cxpkg_xxfclib_dir}/${_cxpkg_notice}")
        install(FILES "${_cxpkg_xxfclib_dir}/${_cxpkg_notice}"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/CXMachOViewer/licenses/xxfclib")
    endif()
endforeach()
foreach(_cxpkg_notice IN ITEMS
    src/algo/bzip2/LICENSE.bzip2
    src/algo/wavpack/LICENSE
    src/algo/packmp3/COPYING
    src/algo/packmp3/COPYING.LESSER
    src/algo/packmp3/PROVENANCE.md
    src/formats/archive/xpk_compressed_file/LICENSE.ancient
    src/die_engine/audio_db/LICENSE.DIE
    src/formats/filesystem/hfsplus/LICENSE.NetBSD
    src/formats/filesystem/hfsplus/LICENSE.Unicode
    src/formats/archive/cab/xx_cab_cp932.LICENSE
    src/formats/installer/fead/ZLIB_LICENSE.txt)
    if(EXISTS "${_cxpkg_xxfclib_dir}/${_cxpkg_notice}")
        get_filename_component(_cxpkg_notice_subdir "${_cxpkg_notice}" DIRECTORY)
        install(FILES "${_cxpkg_xxfclib_dir}/${_cxpkg_notice}"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/CXMachOViewer/licenses/xxfclib/${_cxpkg_notice_subdir}")
    endif()
endforeach()
if(DEFINED XXFORMATVIEWER_CDISASM_DIR)
    set(_cxpkg_cdisasm_dir "${XXFORMATVIEWER_CDISASM_DIR}")
else()
    set(_cxpkg_cdisasm_dir "${_cxmacho_dependencies}/cdisasm")
endif()
foreach(_cxpkg_notice IN ITEMS LICENSE THIRD_PARTY_NOTICES.md)
    if(EXISTS "${_cxpkg_cdisasm_dir}/${_cxpkg_notice}")
        install(FILES "${_cxpkg_cdisasm_dir}/${_cxpkg_notice}"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/CXMachOViewer/licenses/cdisasm")
    endif()
endforeach()
if(IS_DIRECTORY "${_cxpkg_cdisasm_dir}/LICENSES")
    install(DIRECTORY "${_cxpkg_cdisasm_dir}/LICENSES/"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/CXMachOViewer/licenses/cdisasm/LICENSES"
        FILES_MATCHING PATTERN "*.txt")
endif()
unset(_cxpkg_cdisasm_dir)
unset(_cxpkg_xxfclib_dir)
unset(_cxpkg_notice)
unset(_cxpkg_notice_subdir)

# Bundle the MSVC release runtime with portable Windows packages.
if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION "${CMAKE_INSTALL_BINDIR}")
    set(CMAKE_INSTALL_UCRT_LIBRARIES TRUE)
    include(InstallRequiredSystemLibraries)
endif()

# ---- Packaging (CPack) ------------------------------------------------------
# Windows: portable ZIP. Linux: TGZ, DEB and (with rpmbuild) RPM. macOS:
# DragNDrop disk image and TGZ. The scripts in packaging/<OS> drive these.
string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" _cxpkg_processor)
if(WIN32)
    if(CMAKE_GENERATOR_PLATFORM)
        string(TOLOWER "${CMAKE_GENERATOR_PLATFORM}" _cxpkg_arch)
    elseif(CMAKE_C_COMPILER_ARCHITECTURE_ID MATCHES "^[Aa][Rr][Mm]64$")
        set(_cxpkg_arch "arm64")
    elseif(CMAKE_C_COMPILER_ARCHITECTURE_ID MATCHES "^[Xx]64$")
        set(_cxpkg_arch "x64")
    elseif(CMAKE_C_COMPILER_ARCHITECTURE_ID MATCHES "^[Xx]86$")
        set(_cxpkg_arch "win32")
    elseif(_cxpkg_processor MATCHES "arm64|aarch64")
        set(_cxpkg_arch "arm64")
    elseif(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(_cxpkg_arch "x64")
    else()
        set(_cxpkg_arch "win32")
    endif()
    if(_cxpkg_arch STREQUAL "x64")
        set(_cxpkg_package_suffix "win64")
    elseif(_cxpkg_arch STREQUAL "arm64")
        set(_cxpkg_package_suffix "winarm64")
    else()
        set(_cxpkg_package_suffix "win32")
    endif()
    set(CPACK_GENERATOR "ZIP")
    set(CPACK_PACKAGE_FILE_NAME
        "cxmachoviewer_${_cxpkg_package_suffix}_portable_${PROJECT_VERSION}")
    unset(_cxpkg_arch)
    unset(_cxpkg_package_suffix)
elseif(APPLE)
    if("arm64" IN_LIST CMAKE_OSX_ARCHITECTURES AND "x86_64" IN_LIST CMAKE_OSX_ARCHITECTURES)
        set(_cxpkg_processor "universal2")
    elseif(CMAKE_OSX_ARCHITECTURES)
        string(JOIN "-" _cxpkg_processor ${CMAKE_OSX_ARCHITECTURES})
    endif()
    set(CPACK_GENERATOR "DragNDrop;TGZ")
    set(CPACK_PACKAGE_FILE_NAME
        "cxmachoviewer_macos_${_cxpkg_processor}_${PROJECT_VERSION}")
    set(CPACK_DMG_VOLUME_NAME "CXMachOViewer ${PROJECT_VERSION}")
else()
    set(CPACK_GENERATOR "TGZ;DEB")
    find_program(_cxpkg_rpmbuild rpmbuild)
    if(_cxpkg_rpmbuild)
        list(APPEND CPACK_GENERATOR "RPM")
    endif()
    unset(_cxpkg_rpmbuild CACHE)
    set(CPACK_PACKAGE_FILE_NAME
        "cxmachoviewer_linux_${_cxpkg_processor}_${PROJECT_VERSION}")
endif()
unset(_cxpkg_processor)

set(CPACK_PACKAGE_NAME "cxmachoviewer")
set(CPACK_PACKAGE_VENDOR "hors")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "CXMachOViewer - Mach-O (macOS/iOS executable) viewer: console, terminal and native GUI")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/horsicq")
set(CPACK_PACKAGE_CONTACT "hors <horsicq@gmail.com>")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "CXMachOViewer")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
if(MSVC)
    # Keep MSVC executables intact; a host GNU strip may rewrite PE headers.
    set(CPACK_STRIP_FILES OFF)
else()
    set(CPACK_STRIP_FILES ON)
endif()
set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "MIT")
set(CPACK_RPM_PACKAGE_GROUP "Development/Tools")
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_SOURCE_GENERATOR "TGZ")
set(CPACK_SOURCE_IGNORE_FILES "/build/;/\\.git/;/release/;__pycache__")
include(CPack)
