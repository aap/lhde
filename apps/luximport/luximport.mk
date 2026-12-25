# luximport: the Install Windows Files wizard over lhde-import (docs/USAGE.md "Installing Windows files"); Display Properties'
# Appearance tab starts it (Install...). Installed.
LUXIMPORT_OBJS = $(call app_objs,luximport)
build/bin/luximport: $(LUXIMPORT_OBJS) $(WUX_APP_DEPS) $(WUX_APP_FILEDIALOG)
	$(app_link)
$(O)/apps/luximport/luximport.o: apps/luximport/luximport.res
APPS += luximport
apps programs: build/bin/luximport
