CXX = g++
CXXFLAGS = -std=c++11 -Wall $(shell pkg-config --cflags gio-2.0)
LDFLAGS = $(shell pkg-config --libs gio-2.0)
TARGET = ble_monitor

all: $(TARGET)

$(TARGET): ble_monitor.cpp
	$(CXX) $(CXXFLAGS) -o $(TARGET) ble_monitor.cpp $(LDFLAGS)

clean:
	rm -f $(TARGET)

.PHONY: all clean
