cmake_minimum_required(VERSION 3.24)
set(GENESIS_RECOMP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/segagenesisrecomp" CACHE PATH "Genesis engine checkout")
include("${GENESIS_RECOMP_ROOT}/cmake/GenesisTitle.cmake")
genesisrecomp_add_title(MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/title.json")

# MSYS2 ships SDL2.dll as sdl2-compat, which loads SDL3.dll at run time. The
# engine stages only static imports, so stage SDL3.dll and its own
# dependencies (libiconv-2.dll) too; without it the exe
# fails outside an MSYS2 shell with STATUS_DLL_INIT_FAILED (0xC0000142).
if(WIN32 AND MINGW AND TARGET PicaPauRecomp AND EXISTS "${GENESIS_MINGW_ROOT}/bin/SDL3.dll")
    add_custom_command(TARGET PicaPauRecomp POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${GENESIS_MINGW_ROOT}/bin/SDL3.dll" "$<TARGET_FILE_DIR:PicaPauRecomp>"
        COMMAND "${CMAKE_COMMAND}"
            "-DGENESIS_RUNTIME_EXE=$<TARGET_FILE:PicaPauRecomp>"
            "-DGENESIS_RUNTIME_LIBRARY=$<TARGET_FILE_DIR:PicaPauRecomp>/SDL3.dll"
            "-DGENESIS_RUNTIME_BIN=${GENESIS_MINGW_ROOT}/bin"
            "-DGENESIS_RUNTIME_OBJDUMP=${CMAKE_OBJDUMP}"
            -P "${GENESIS_RECOMP_ROOT}/cmake/GenesisStageRuntime.cmake"
        VERBATIM)
endif()
