# Simulatore su PC dell'interfaccia (serve solo per controllare la grafica).
LVGL ?= ../.pio/libdeps/crowpanel7/lvgl
AJSON ?= ../.pio/libdeps/crowpanel7/ArduinoJson/src
BUILD = build
INC = -I../include -Istubs -I$(LVGL) -I$(AJSON) -I../src
DEFS = -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE
CFLAGS = -O2 -g $(INC) $(DEFS) -w
LVSRC = $(shell find $(LVGL)/src -name '*.c')
APPSRC = ../src/ui_common.cpp ../src/ui_icon.cpp ../src/ui_main.cpp ../src/ui_chart.cpp ../src/ui_settings.cpp ../src/weather_parse.cpp
FONTS = $(wildcard ../src/fonts/*.c)
OBJ = $(patsubst %.c,$(BUILD)/%.o,$(notdir $(LVSRC) $(FONTS))) $(patsubst %.cpp,$(BUILD)/%.o,$(notdir $(APPSRC))) $(BUILD)/sim_main.o
VPATH = $(sort $(dir $(LVSRC) $(FONTS) $(APPSRC)))
sim: $(OBJ)
	g++ -o $@ $^ -lm
$(BUILD)/%.o: %.c | $(BUILD)
	gcc $(CFLAGS) -c $< -o $@
$(BUILD)/%.o: %.cpp | $(BUILD)
	g++ -std=gnu++17 $(CFLAGS) -c $< -o $@
$(BUILD)/sim_main.o: sim_main.cpp | $(BUILD)
	g++ -std=gnu++17 $(CFLAGS) -c $< -o $@
$(BUILD):
	mkdir -p $(BUILD)
clean:
	rm -rf $(BUILD) sim
