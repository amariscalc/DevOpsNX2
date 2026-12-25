ifeq ($(strip $(DEVKITPRO)),)
$(error DEVKITPRO is not set)
endif
include $(DEVKITPRO)/libounce/switch2_rules

TARGET := DevOpsNX2
APP_TITLE := DevOpsNX2
APP_AUTHOR := Alberto Antonio Mariscal Casado
APP_VERSION := 0.0.8
BUILD := build
SOURCES := src
ROMFS := romfs
ARCH := $(SWITCH2_CPU) -mtp=soft -fPIE
CXXFLAGS = -g -O2 -Wall -Wextra -std=gnu++17 -ffunction-sections $(ARCH) $(INCLUDE) -D__SWITCH__
LDFLAGS = -specs=$(DEVKITPRO)/libounce/switch.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
PC = PKG_CONFIG_LIBDIR=$(DEVKITPRO)/portlibs/switch/lib/pkgconfig PKG_CONFIG_PATH= pkg-config
LIBS := -Wl,--start-group $(shell $(PC) --static --libs sdl2 libcurl) -lmbedtls -lmbedx509 -lmbedcrypto -lz -lnx -Wl,--end-group
ifeq ($(ENABLE_SSH),1)
CXXFLAGS += -DDEVOPS_HAVE_SSH2
LIBS := -Wl,--start-group $(shell $(PC) --static --libs sdl2 libcurl libssh2) -lmbedtls -lmbedx509 -lmbedcrypto -lz -lnx -Wl,--end-group
endif
LIBDIRS := $(PORTLIBS) $(LIBNX)
ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT := $(CURDIR)/$(TARGET)
export TOPDIR := $(CURDIR)
export VPATH := $(CURDIR)/$(SOURCES)
export DEPSDIR := $(CURDIR)/$(BUILD)
export LD := $(CXX)
export OFILES := $(notdir $(wildcard $(SOURCES)/*.cpp))
export OFILES := $(OFILES:.cpp=.o)
export INCLUDE := $(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/src
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)
export NROFLAGS := --icon=$(TOPDIR)/icon.jpg --nacp=$(OUTPUT).nacp --romfsdir=$(CURDIR)/$(ROMFS)
.PHONY: all clean $(BUILD)
all: $(BUILD)
$(BUILD):
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(TOPDIR)/Makefile
clean:
	@rm -rf $(BUILD) $(TARGET).nro $(TARGET).elf $(TARGET).nacp
else
.PHONY: all
all: $(OUTPUT).nro
$(OUTPUT).nro: $(OUTPUT).elf $(OUTPUT).nacp $(TOPDIR)/icon.jpg
$(OUTPUT).elf: $(OFILES)
-include $(OFILES:.o=.d)
endif
