CC = c++
CFLAGS = -std=c++17 -lcurl -I include/
TARGET = ./bgpsimulator
SRC = src/*.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC)

test:
	pytest

clean:
	rm -f $(TARGET)