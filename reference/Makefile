CC = gcc
CFLAGS = -Wall -Wextra -I./include -I./unity -I./test/mocks -DUNITY_INCLUDE_CONFIG_H -g

BUILD_DIR = build_tests
TARGET = $(BUILD_DIR)/esp_unity_test_runner

SRCS = \
	unity/unity.c \
	src/sensor_gas.c \
	src/sensor_flame.c \
	src/alarm_logic.c \
	src/wifi_manager.c \
	test/mocks/mock_esp_hal.c \
	test/test_sensor_gas.c \
	test/test_sensor_flame.c \
	test/test_wifi_connection.c \
	test/test_runner_main.c

OBJS = $(patsubst %.c, $(BUILD_DIR)/%.o, $(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	@mkdir -p $(dir $@)
	@echo "[LINK] $@"
	@$(CC) $(OBJS) -o $@

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	@echo "[CC] $<"
	@$(CC) $(CFLAGS) -c $< -o $@

test: $(TARGET)
	@echo ""
	@echo "========================================================="
	@echo "             CHAY BO TEST UNITY TEST FRAMEWORK           "
	@echo "========================================================="
	@./$(TARGET)

clean:
	@rm -rf $(BUILD_DIR)
	@echo "[CLEAN] Build directory removed."

.PHONY: all test clean
