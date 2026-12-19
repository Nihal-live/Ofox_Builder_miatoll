#
#	This file is part of the OrangeFox Recovery Project
# 	Copyright (C) 2023-2026 The OrangeFox Recovery Project
#
#	OrangeFox is free software: you can redistribute it and/or modify
#	it under the terms of the GNU General Public License as published by
#	the Free Software Foundation, either version 3 of the License, or
#	any later version.
#
#	OrangeFox is distributed in the hope that it will be useful,
#	but WITHOUT ANY WARRANTY; without even the implied warranty of
#	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#	GNU General Public License for more details.
#
# 	This software is released under GPL version 3 or any later version.
#	See <http://www.gnu.org/licenses/>.
#
# 	Please maintain this if you use this script or any part of it
#

# OrangeFox-specific settings #

# screen settings
OF_SCREEN_H := 2400
OF_STATUS_H := 108
OF_STATUS_INDENT_LEFT := 48
OF_STATUS_INDENT_RIGHT := 48
OF_CLOCK_POS := 1
OF_USE_GREEN_LED := 0
OF_HIDE_NOTCH := 1
OF_DONT_PATCH_ENCRYPTED_DEVICE := 1
OF_NO_TREBLE_COMPATIBILITY_CHECK := 1
OF_QUICK_BACKUP_LIST := /boot;/data;
OF_ENABLE_LPTOOLS := 1

# number of list options before scrollbar creation
OF_OPTIONS_LIST_NUM := 11

# maximum permissible splash image size (in kilobytes); do *NOT* increase!
OF_SPLASH_MAX_SIZE := 130

# ensure that /sdcard is bind-unmounted before f2fs data repair or format (required for FBE v1)
OF_UNBIND_SDCARD_F2FS := 1

# Torch. Both atoll variants expose led:torch_0 / led:switch_0, which
# OrangeFox auto-detects when these paths are left empty.
OF_FLASHLIGHT_ENABLE := 1

# FBEv2
ifeq ($(FOX_VARIANT),FBEv2)
	# no additional check for MIUI props
        OF_NO_ADDITIONAL_MIUI_PROPS_CHECK := 1

   	# dispense with the entire OTA menu
   	OF_DISABLE_OTA_MENU := 1

else # FBEv1

   	# prevent MIUI from overwriting OrangeFox
   	OF_PATCH_AVB20 := 1

       	# MIUI/delta incremental OTA stuff
       	OF_NO_MIUI_PATCH_WARNING := 1
       	OF_KEEP_DM_VERITY := 1
       	OF_DISABLE_MIUI_OTA_BY_DEFAULT := 1
   	OF_SUPPORT_ALL_BLOCK_OTA_UPDATES := 1
   	OF_FIX_OTA_UPDATE_MANUAL_FLASH_ERROR := 1
endif

# build all the partition tools
OF_ENABLE_ALL_PARTITION_TOOLS := 1

# use legacy code for wrong clock issues
OF_USE_LEGACY_TIME_FIXUP := 1

# FRP
OF_ENABLE_FRP_ADDON := 1

# add dmctl
OF_USE_DMCTL := 1

# enable USB storage / MTP
OF_ENABLE_USB_STORAGE := 1

# don't keep log history - only use for Stable releases
ifeq ($(FOX_BUILD_TYPE),Stable)
   OF_DONT_KEEP_LOG_HISTORY := 1
endif
#
