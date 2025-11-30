CC = c++
CFLAGS = -Wall -Wextra -std=c++17 -lcurl -lbz2 -I include/
TARGET = ./bgpsimulator
SRC = src/*.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

test:
	pytest

clean:
	rm -f $(TARGET)