# Use the local FreeRTOS port with the SDK's lwIP core and API.
CSRCS_RELATIVE_FILES := $(filter-out ports/%,$(CSRCS_RELATIVE_FILES))
ABSOLUTE_CFILES := $(filter-out $(LWIP_RT_C_DIR)/ports/% $(LWIP_RT_C_DIR)/apps/%,$(ABSOLUTE_CFILES))
ABSOLUTE_CFILES += $(PROJECT_DIR)/arch/sys_arch.c
