# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(hello_world)

target_sources(app PRIVATE 
               src/nrf_ai_generated/nrf_edgeai_user_model.c
               src/bmi2.c
               src/bmi270.c
               src/bmi270_context.c
               src/bmi270_init.c
               src/max98361aewl+.c
               src/amrwb_nrf.c
               src/main.c
)

target_include_directories(app PRIVATE src)

# ============================================================
# Duong dan goc toi ma nguon AMR-WB
# ============================================================
set(AMRWB_ROOT      "${CMAKE_CURRENT_SOURCE_DIR}")
set(WRAPPER_ROOT    "${AMRWB_ROOT}/amrwb_lib/amrwb")
set(OSCL_ROOT       "${AMRWB_ROOT}/amrwb_lib/oscl")
set(COMMON_INC_ROOT "${AMRWB_ROOT}/amrwb_lib/opencore/common/include")
set(AMR_WB_ROOT     "${AMRWB_ROOT}/amrwb_lib/opencore/amr_wb")

foreach(REQUIRED_DIR ${WRAPPER_ROOT} ${OSCL_ROOT} ${AMR_WB_ROOT})
    if(NOT EXISTS "${REQUIRED_DIR}")
        message(FATAL_ERROR "Khong tim thay thu muc bat buoc: ${REQUIRED_DIR}")
    endif()
endforeach()

# ============================================================
# Gom source AMR-WB decoder
# ============================================================
file(GLOB_RECURSE AMRWB_SOURCES "${AMR_WB_ROOT}/src/*.cpp")

# Loai bo lop API C++ cap cao (OSCL/CDecoder_AMR_WB) - khong can thiet
# vi wrapper.cpp goi truc tiep pvDecoder_AmrWb() (ham C-style trong
# pvamrwbdecoder.cpp)
list(FILTER AMRWB_SOURCES EXCLUDE REGEX ".*/decoder_amr_wb\\.cpp$")

set(WRAPPER_SOURCE "${WRAPPER_ROOT}/wrapper.cpp")

add_library(amrwb_dec STATIC
    ${AMRWB_SOURCES}
    ${WRAPPER_SOURCE}
)

target_link_libraries(amrwb_dec PRIVATE zephyr_interface)

target_include_directories(amrwb_dec PUBLIC
    ${WRAPPER_ROOT}
    ${OSCL_ROOT}
    ${COMMON_INC_ROOT}
    "${AMR_WB_ROOT}/include"
    "${AMR_WB_ROOT}/src"
)

target_compile_options(amrwb_dec PRIVATE -w)

target_link_libraries(app PRIVATE amrwb_dec)