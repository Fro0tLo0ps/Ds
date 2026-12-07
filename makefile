WONDERFUL_TOOLCHAIN ?= /opt/wonderful
BLOCKSDS ?= $(WONDERFUL_TOOLCHAIN)/thirdparty/blocksds/core
ARM_NONE_EABI_PATH ?= $(WONDERFUL_TOOLCHAIN)/toolchain/gcc-arm-none-eabi/bin/

NAME		:= ds_survival
GAME_TITLE	:= DS SURVIVAL
GAME_SUBTITLE	:= Wilderness Homebrew

SOURCES		:= source
INCLUDES	:= include

ARCH		:= -mthumb -mcpu=arm946e-s+nofp
WARNFLAGS	:= -Wall

INCLUDEFLAGS	:= $(foreach path,$(INCLUDES),-I$(path)) \
		   -isystem $(BLOCKSDS)/libs/libnds/include

LIBDIRS		:= $(BLOCKSDS)/libs/libnds
LIBDIRSFLAGS	:= $(foreach path,$(LIBDIRS),-L$(path)/lib)

CFLAGS		:= $(ARCH) $(WARNFLAGS) -O2 -ffunction-sections -fdata-sections \
		   $(INCLUDEFLAGS) -DARM9 -std=gnu17

LDFLAGS		:= $(ARCH) $(LIBDIRSFLAGS) -Wl,--gc-sections \
		   -specs=$(BLOCKSDS)/sys/crts/ds_arm9.specs

LIBS		:= -Wl,--start-group -lnds9 -lc -Wl,--end-group

BUILDDIR	:= build
ELF		:= $(BUILDDIR)/$(NAME).elf
ROM		:= $(NAME).nds

CFILES		:= $(foreach dir,$(SOURCES),$(wildcard $(dir)/*.c))
OBJS		:= $(addprefix $(BUILDDIR)/,$(CFILES:.c=.o))

all: $(ROM)

$(ROM): $(ELF)
	$(BLOCKSDS)/tools/ndstool/ndstool -c $@ \
		-9 $< \
		-b $(BLOCKSDS)/sys/icon.bmp "$(GAME_TITLE);$(GAME_SUBTITLE)"

$(ELF): $(OBJS)
	@mkdir -p $(@D)
	$(ARM_NONE_EABI_PATH)arm-none-eabi-gcc $(OBJS) $(LDFLAGS) $(LIBS) -o $@

$(BUILDDIR)/%.o: %.c
	@mkdir -p $(@D)
	$(ARM_NONE_EABI_PATH)arm-none-eabi-gcc $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILDDIR) $(ROM)
