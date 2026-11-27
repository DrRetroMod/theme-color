# SPDX-License-Identifier: GPL-3.0-only
main_SOURCES := main.c theme.c art.c save.c color.c presets.c
editor_SOURCES := editor.c color.c presets.c
include $(or $(SDK),$(error set SDK to the RepriseOS RVX SDK))/rv.mk
