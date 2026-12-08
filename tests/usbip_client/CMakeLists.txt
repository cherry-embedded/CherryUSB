# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.13)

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

set(LWIP_DHCP 0)

find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(usbip_client)

sdk_compile_definitions(-D__DISABLE_AUTO_NEGO=0)
if (NOT DEFINED LWIP_DHCP)
    set(LWIP_DHCP 0)
endif()
sdk_compile_definitions(-DLWIP_DHCP=${LWIP_DHCP})
sdk_compile_definitions(-DLWIP_TIMEVAL_PRIVATE=0)
sdk_compile_definitions(-DUSE_LWIPOPTS_APP_H=1)
sdk_compile_definitions(-DUSE_NONVECTOR_MODE=1)
sdk_compile_definitions(-DDISABLE_IRQ_PREEMPTIVE=1)
sdk_compile_definitions(-DLWIP_SUPPORT_CUSTOM_PBUF=1)

sdk_inc(ports/freertos)
sdk_inc(ports/freertos/arch)
sdk_inc(common)
sdk_inc(common/single)
sdk_inc(common/utils)
sdk_inc(inc)
sdk_inc(inc/app)

sdk_app_src(ports/freertos/arch/sys_arch.c)
sdk_app_src(ports/freertos/ethernetif.c)
sdk_app_src(common/single/common.c)
sdk_app_src(common/enet_phy_adaptive_lwip.c)
sdk_app_src(common/single/netconf.c)
sdk_app_src(common/utils/utils.c)

foreach(setting IP0_CONFIG NETMASK0_CONFIG GW0_CONFIG)
    if(DEFINED ${setting})
        sdk_compile_definitions(-D${setting}=${${setting}})
    endif()
endforeach()

set(CONFIG_CHERRYUSB 1)
set(CONFIG_CHERRYUSB_HOST 1)
set(CONFIG_CHERRYUSB_HOST_VHCI 1)

add_subdirectory(../.. cherryusb)

generate_ide_projects()
