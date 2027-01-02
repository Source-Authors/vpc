ifneq "$(LINUX_TOOLS_PATH)" ""
TOOL_PATH = $(LINUX_TOOLS_PATH)/
endif

NAME=vstdlib
SRCROOT=..
TARGET_PLATFORM=linuxarm64
TARGET_PLATFORM_EXT=
USE_VALVE_BINDIR=0
PWD:=$(shell $(TOOL_PATH)pwd)
PROJECT_DEPENDENCIES =

# If no configuration is specified, "release" will be used.
ifeq "$(CFG)" ""
	CFG = release
endif

#
#
# CFG=debug
#
#

ifeq "$(CFG)" "debug"

GCC_ExtraCompilerFlags=-U_FORTIFY_SOURCE
GCC_ExtraLinkerFlags=
GCC_CustomVersionScript=
EntryPoint=
IgnoreAllDefaultLibraries=no
BufferSecurityCheck=Yes
SymbolVisibility=hidden
TreatWarningsAsErrors=false
OptimizerLevel=-gdwarf-4 -g2 $(OptimizerLevel_CompilerSpecific)
SystemLibraries=
DLL_EXT=arm64.so
SYM_EXT=.dbg
FORCEINCLUDES= 
DEFINES= -DVPC -DDEBUG -D_DEBUG -DGNUC -DPOSIX -D_DLL_EXT=arm64.so -D_LINUX -DLINUX -DPLATFORM_64BITS -DPOSIX -D_POSIX -DDLLNAME=vstdlib -DBINK_VIDEO -DGL_GLEXT_PROTOTYPES -DDX_TO_GL_ABSTRACTION -DUSE_SDL -DDEV_BUILD -DFRAME_POINTER_OMISSION_DISABLED -DVSTDLIB_DLL_EXPORT -D_EXTERNAL_DLL_EXT=.so -DVPCGAMECAPS=VALVE -DPROJECTDIR="@ROOT@/vstdlib" -D_DLL_EXT=arm64.so -DSOURCE1=1 -DVPCGAME=valve -D_LINUX=1 -D_POSIX=1 -DLINUX=1 -DPOSIX=1 
INCLUDEDIRS += ../common ../public ../public/tier0 ../public/tier1 ../thirdparty/SDL 
CONFTYPE=dll
IMPORTLIBRARY=../lib/public/linux_arm64/libvstdlibarm64.so
GAMEOUTPUTFILE=../../game/bin/linux_arm64/libvstdlibarm64.so
TARGETCOPIES=
OUTPUTFILE=$(OBJ_DIR)/libvstdlibarm64.so


POSTBUILDCOMMAND=IF NOT EXIST "../../game/bin/linux_arm64" MKDIR "../../game/bin/linux_arm64"
COPY 13OUTDIR/SDL3.dll ../../game/bin/linux_arm64/SDL3.dll
IF ERRORLEVEL 1 GOTO BuildEventFailed
IF EXIST 13OUTDIR/SDL3.pdb COPY 13OUTDIR/SDL3.pdb ../../game/bin/linux_arm64/SDL3.pdb
IF ERRORLEVEL 1 GOTO BuildEventFailed




CPPFILES= \
    ../public/tier0/memoverride.cpp \
    coroutine.cpp \
    cvar.cpp \
    jobthread.cpp \
    KeyValuesSystem.cpp \
    osversion.cpp \
    random.cpp \
    vcover.cpp \


LIBFILES = \
    ../lib/public/linux_arm64/tier1arm64.a \
    -L../lib/public/linux_arm64 -ltier0arm64 \


LIBFILENAMES = \
    ../lib/public/linux_arm64/libtier0arm64.so \
    ../lib/public/linux_arm64/tier1arm64.a \



OTHER_DEPENDENCIES = \


-include $(OBJ_DIR)/_other_deps.P


# Include the base makefile now.
include $(SRCROOT)/devtools/makefile_base_posix.mak



ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/memoverride.P
endif

$(OBJ_DIR)/memoverride.o : $(abspath ../public/tier0/memoverride.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/coroutine.P
endif

$(OBJ_DIR)/coroutine.o : $(abspath coroutine.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/cvar.P
endif

$(OBJ_DIR)/cvar.o : $(abspath cvar.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/jobthread.P
endif

$(OBJ_DIR)/jobthread.o : $(abspath jobthread.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/KeyValuesSystem.P
endif

$(OBJ_DIR)/KeyValuesSystem.o : $(abspath KeyValuesSystem.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/osversion.P
endif

$(OBJ_DIR)/osversion.o : $(abspath osversion.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/random.P
endif

$(OBJ_DIR)/random.o : $(abspath random.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/vcover.P
endif

$(OBJ_DIR)/vcover.o : $(abspath vcover.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)


endif # (CFG=debug)



#
#
# CFG=release
#
#

ifeq "$(CFG)" "release"

GCC_ExtraCompilerFlags=-U_FORTIFY_SOURCE
GCC_ExtraLinkerFlags=
GCC_CustomVersionScript=
EntryPoint=
IgnoreAllDefaultLibraries=no
BufferSecurityCheck=Yes
SymbolVisibility=hidden
TreatWarningsAsErrors=false
OptimizerLevel=-gdwarf-4 -g2 $(OptimizerLevel_CompilerSpecific)
SystemLibraries=
DLL_EXT=arm64.so
SYM_EXT=.dbg
FORCEINCLUDES= 
DEFINES= -DVPC -DNDEBUG -DGNUC -DPOSIX -D_DLL_EXT=arm64.so -D_LINUX -DLINUX -DPLATFORM_64BITS -DPOSIX -D_POSIX -DDLLNAME=vstdlib -DBINK_VIDEO -DGL_GLEXT_PROTOTYPES -DDX_TO_GL_ABSTRACTION -DUSE_SDL -DDEV_BUILD -DFRAME_POINTER_OMISSION_DISABLED -DVSTDLIB_DLL_EXPORT -D_EXTERNAL_DLL_EXT=.so -DVPCGAMECAPS=VALVE -DPROJECTDIR="@ROOT@/vstdlib" -D_DLL_EXT=arm64.so -DSOURCE1=1 -DVPCGAME=valve -D_LINUX=1 -D_POSIX=1 -DLINUX=1 -DPOSIX=1 
INCLUDEDIRS += ../common ../public ../public/tier0 ../public/tier1 ../thirdparty/SDL 
CONFTYPE=dll
IMPORTLIBRARY=../lib/public/linux_arm64/libvstdlibarm64.so
GAMEOUTPUTFILE=../../game/bin/linux_arm64/libvstdlibarm64.so
TARGETCOPIES=
OUTPUTFILE=$(OBJ_DIR)/libvstdlibarm64.so


POSTBUILDCOMMAND=IF NOT EXIST "../../game/bin/linux_arm64" MKDIR "../../game/bin/linux_arm64"
COPY 13OUTDIR/SDL3.dll ../../game/bin/linux_arm64/SDL3.dll
IF ERRORLEVEL 1 GOTO BuildEventFailed
IF EXIST 13OUTDIR/SDL3.pdb COPY 13OUTDIR/SDL3.pdb ../../game/bin/linux_arm64/SDL3.pdb
IF ERRORLEVEL 1 GOTO BuildEventFailed




CPPFILES= \
    ../public/tier0/memoverride.cpp \
    coroutine.cpp \
    cvar.cpp \
    jobthread.cpp \
    KeyValuesSystem.cpp \
    osversion.cpp \
    random.cpp \
    vcover.cpp \


LIBFILES = \
    ../lib/public/linux_arm64/tier1arm64.a \
    -L../lib/public/linux_arm64 -ltier0arm64 \


LIBFILENAMES = \
    ../lib/public/linux_arm64/libtier0arm64.so \
    ../lib/public/linux_arm64/tier1arm64.a \



OTHER_DEPENDENCIES = \


-include $(OBJ_DIR)/_other_deps.P


# Include the base makefile now.
include $(SRCROOT)/devtools/makefile_base_posix.mak



ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/memoverride.P
endif

$(OBJ_DIR)/memoverride.o : $(abspath ../public/tier0/memoverride.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/coroutine.P
endif

$(OBJ_DIR)/coroutine.o : $(abspath coroutine.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/cvar.P
endif

$(OBJ_DIR)/cvar.o : $(abspath cvar.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/jobthread.P
endif

$(OBJ_DIR)/jobthread.o : $(abspath jobthread.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/KeyValuesSystem.P
endif

$(OBJ_DIR)/KeyValuesSystem.o : $(abspath KeyValuesSystem.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/osversion.P
endif

$(OBJ_DIR)/osversion.o : $(abspath osversion.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/random.P
endif

$(OBJ_DIR)/random.o : $(abspath random.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/vcover.P
endif

$(OBJ_DIR)/vcover.o : $(abspath vcover.cpp) $(PWD)/vstdlib_linuxarm64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)


endif # (CFG=release)



