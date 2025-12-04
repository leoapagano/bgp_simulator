CC = c++
CFLAGS = -Wall -Wextra -std=c++17 -O3 -g0 -I include/
TARGET = ./bgp_simulator
SRC = src/*.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

test:
	pytest

clean:
	rm -f $(TARGET)