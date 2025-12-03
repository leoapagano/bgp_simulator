CC = c++
CFLAGS = -Wall -Wextra -std=c++17 -I include/
LDFLAGS = -lcurl -lbz2
TARGET = ./bgp_simulator
SRC = src/*.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) $(LDFLAGS)

test:
	pytest

clean:
	rm -f $(TARGET)