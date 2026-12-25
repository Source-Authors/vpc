ifneq "$(LINUX_TOOLS_PATH)" ""
TOOL_PATH = $(LINUX_TOOLS_PATH)/
endif

NAME=launcher_main
SRCROOT=..
TARGET_PLATFORM=linux64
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

GCC_ExtraCompilerFlags=
GCC_ExtraLinkerFlags=-Wl,--no-as-needed -ltcmalloc_minimal -Wl,--as-needed
GCC_CustomVersionScript=
EntryPoint=
IgnoreAllDefaultLibraries=no
BufferSecurityCheck=Yes
SymbolVisibility=hidden
TreatWarningsAsErrors=false
OptimizerLevel=-gdwarf-4 -g2 $(OptimizerLevel_CompilerSpecific)
SystemLibraries=
DLL_EXT=64.so
SYM_EXT=.dbg
FORCEINCLUDES= 
DEFINES= -DVPC -DDEBUG -D_DEBUG -DGNUC -DPOSIX -D_DLL_EXT=64.so -D_LINUX -DLINUX -DPLATFORM_64BITS -DPOSIX -D_POSIX -DEXENAME=hl2_linux -DBINK_VIDEO -DGL_GLEXT_PROTOTYPES -DDX_TO_GL_ABSTRACTION -DUSE_SDL -DDEV_BUILD -DFRAME_POINTER_OMISSION_DISABLED -D_XM_SSE3_INTRINSICS_ -D_XM_SSE4_INTRINSICS_ -D_EXTERNAL_DLL_EXT=.so -DVPCGAMECAPS=VALVE -DPROJECTDIR="@ROOT@/launcher_main" -D_DLL_EXT=64.so -DSOURCE1=1 -DVPCGAME=valve -D_LINUX=1 -D_POSIX=1 -DLINUX=1 -DPOSIX=1 
INCLUDEDIRS += ../common ../public ../public/tier0 ../public/tier1 ../thirdparty/SDL 
CONFTYPE=exe
GAMEOUTPUTFILE=
TARGETCOPIES=
OUTPUTFILE=../../game/hl2_linux


POSTBUILDCOMMAND=IF NOT EXIST "../../game" MKDIR "../../game"
COPY 13OUTDIR/SDL3.dll ../../game/SDL3.dll
IF ERRORLEVEL 1 GOTO BuildEventFailed
IF EXIST 13OUTDIR/SDL3.pdb COPY 13OUTDIR/SDL3.pdb ../../game/SDL3.pdb
IF ERRORLEVEL 1 GOTO BuildEventFailed




CPPFILES= \
    ../public/tier0/memoverride.cpp \
    main_posix.cpp \


LIBFILES = \
    -L../thirdparty/gperftools-2.0/.libs -ltcmalloc_minimal \


LIBFILENAMES = \
    ../thirdparty/gperftools-2.0/.libs/libtcmalloc_minimal.so \



OTHER_DEPENDENCIES = \


-include $(OBJ_DIR)/_other_deps.P


# Include the base makefile now.
include $(SRCROOT)/devtools/makefile_base_posix.mak



ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/memoverride.P
endif

$(OBJ_DIR)/memoverride.o : $(abspath ../public/tier0/memoverride.cpp) $(PWD)/launcher_main_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/main_posix.P
endif

$(OBJ_DIR)/main_posix.o : $(abspath main_posix.cpp) $(PWD)/launcher_main_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)


endif # (CFG=debug)



#
#
# CFG=release
#
#

ifeq "$(CFG)" "release"

GCC_ExtraCompilerFlags=
GCC_ExtraLinkerFlags=-Wl,--no-as-needed -ltcmalloc_minimal -Wl,--as-needed
GCC_CustomVersionScript=
EntryPoint=
IgnoreAllDefaultLibraries=no
BufferSecurityCheck=Yes
SymbolVisibility=hidden
TreatWarningsAsErrors=false
OptimizerLevel=-gdwarf-4 -g2 $(OptimizerLevel_CompilerSpecific)
SystemLibraries=
DLL_EXT=64.so
SYM_EXT=.dbg
FORCEINCLUDES= 
DEFINES= -DVPC -DNDEBUG -DGNUC -DPOSIX -D_DLL_EXT=64.so -D_LINUX -DLINUX -DPLATFORM_64BITS -DPOSIX -D_POSIX -DEXENAME=hl2_linux -DBINK_VIDEO -DGL_GLEXT_PROTOTYPES -DDX_TO_GL_ABSTRACTION -DUSE_SDL -DDEV_BUILD -DFRAME_POINTER_OMISSION_DISABLED -D_XM_SSE3_INTRINSICS_ -D_XM_SSE4_INTRINSICS_ -D_EXTERNAL_DLL_EXT=.so -DVPCGAMECAPS=VALVE -DPROJECTDIR="@ROOT@/launcher_main" -D_DLL_EXT=64.so -DSOURCE1=1 -DVPCGAME=valve -D_LINUX=1 -D_POSIX=1 -DLINUX=1 -DPOSIX=1 
INCLUDEDIRS += ../common ../public ../public/tier0 ../public/tier1 ../thirdparty/SDL 
CONFTYPE=exe
GAMEOUTPUTFILE=
TARGETCOPIES=
OUTPUTFILE=../../game/hl2_linux


POSTBUILDCOMMAND=IF NOT EXIST "../../game" MKDIR "../../game"
COPY 13OUTDIR/SDL3.dll ../../game/SDL3.dll
IF ERRORLEVEL 1 GOTO BuildEventFailed
IF EXIST 13OUTDIR/SDL3.pdb COPY 13OUTDIR/SDL3.pdb ../../game/SDL3.pdb
IF ERRORLEVEL 1 GOTO BuildEventFailed




CPPFILES= \
    ../public/tier0/memoverride.cpp \
    main_posix.cpp \


LIBFILES = \
    -L../thirdparty/gperftools-2.0/.libs -ltcmalloc_minimal \


LIBFILENAMES = \
    ../thirdparty/gperftools-2.0/.libs/libtcmalloc_minimal.so \



OTHER_DEPENDENCIES = \


-include $(OBJ_DIR)/_other_deps.P


# Include the base makefile now.
include $(SRCROOT)/devtools/makefile_base_posix.mak



ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/memoverride.P
endif

$(OBJ_DIR)/memoverride.o : $(abspath ../public/tier0/memoverride.cpp) $(PWD)/launcher_main_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/main_posix.P
endif

$(OBJ_DIR)/main_posix.o : $(abspath main_posix.cpp) $(PWD)/launcher_main_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)


endif # (CFG=release)



