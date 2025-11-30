CC = c++
CFLAGS = -Wall -Wextra -std=c++17 -lcurl -lbz2 -I include/
TARGET = ./bgp_simulator
SRC = src/*.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

test:
	pytest

clean:
	rm -f $(TARGET)