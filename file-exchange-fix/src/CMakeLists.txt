cmake_minimum_required(VERSION 3.13)
project(FileExchangeFix C)

# The PowerPC half of File Exchange Fix, fxfix_resident.pef: a fragment in the shape of a native driver. Its main is DoDriverIO, which
# patch-pef-main.py writes in after MakePEF. The 68K half and the packing are build.sh's, which also calls this.
add_library(FxFixResident SHARED fxfix_resident.c)
target_compile_options(FxFixResident PRIVATE -O2 -Wall -Wextra -Wno-multichar -Werror=type-limits)
target_link_options(FxFixResident PRIVATE "-Wl,-bE:${CMAKE_CURRENT_SOURCE_DIR}/fxfix_resident.exp")     # (LINK_FLAGS would cut the path at a space)
target_link_libraries(FxFixResident NameRegistryLib DriverServicesLib DriverLoaderLib InterfaceLib)

set(PATCH_MAIN ${CMAKE_CURRENT_SOURCE_DIR}/../scripts/patch-pef-main.py)
add_custom_command(OUTPUT fxfix_resident.pef
    COMMAND ${MAKE_PEF} libFxFixResident.so -o fxfix_resident.pef
    COMMAND /usr/bin/env python3 -I ${PATCH_MAIN} fxfix_resident.pef DoDriverIO
    DEPENDS FxFixResident ${PATCH_MAIN})
add_custom_target(fxfix_pef ALL DEPENDS fxfix_resident.pef)
