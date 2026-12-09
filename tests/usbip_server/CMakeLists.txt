# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.15)

if(NOT HPM_BUILD_TYPE)
    set(HPM_BUILD_TYPE flash_xip)
endif()

set(CONFIG_FREERTOS 1)
set(CONFIG_LWIP 1)
set(CONFIG_LWIP_STRERR 1)
set(CONFIG_LWIP_SOCKET_API 1)
set(CONFIG_ENET_PHY 1)
set(APP_USE_ENET_PORT_COUNT 1)
set(CONFIG_CHERRYSH 1)
set(CONFIG_CHERRYSH_INTERFACE uart)
option(LWIP_DHCP "Obtain the test board's address using DHCP" OFF)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(usbip_server)

sdk_compile_definitions(
    -D__DISABLE_AUTO_NEGO=0
    -DLWIP_DHCP=$<BOOL:${LWIP_DHCP}>
    -DLWIP_TIMEVAL_PRIVATE=0
    -DUSE_LWIPOPTS_APP_H=1
    -DUSE_NONVECTOR_MODE=1
    -DDISABLE_IRQ_PREEMPTIVE=1
    -DLWIP_SUPPORT_CUSTOM_PBUF=1
)

foreach(setting IP0_CONFIG NETMASK0_CONFIG GW0_CONFIG)
    if(DEFINED ${setting})
        sdk_compile_definitions(-D${setting}=${${setting}})
    endif()
endforeach()

target_include_directories(${HPM_SDK_LIB_ITF} BEFORE INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/inc"
    "${CMAKE_CURRENT_SOURCE_DIR}/common"
)
sdk_inc(ports/freertos ports/freertos/arch common/single common/utils)

sdk_app_src(
    src/main.c
    ports/freertos/arch/sys_arch.c
    ports/freertos/ethernetif.c
    common/single/common.c
    common/enet_phy_adaptive_lwip.c
    common/single/netconf.c
    common/utils/utils.c
)

set(CONFIG_CHERRYUSB 1)
set(CONFIG_CHERRYUSB_HOST 1)
set(CONFIG_CHERRYUSB_HOST_USBIPD 1)
add_subdirectory(../.. cherryusb)

generate_ide_projects()
