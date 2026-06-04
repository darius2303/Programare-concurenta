CC=gcc
CFLAGS=-std=c17 -Wall -Wextra -Wpedantic -pthread
TARGET=tema9
TEST_DIR=.test_tema9
TEST_OUT=.test_tema9.out

.PHONY: all test clean clean-test

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) main.c -o $(TARGET)

test: $(TARGET)
	rm -rf $(TEST_DIR) $(TEST_OUT)
	mkdir -p $(TEST_DIR)/sub
	printf 'unu doi trei\n\npatru\n' > $(TEST_DIR)/a.txt
	printf 'abcde f\nzz\n' > $(TEST_DIR)/sub/b.txt
	printf 'nu trebuie citit\n' > $(TEST_DIR)/ignorat.md
	./$(TARGET) $(TEST_DIR) > $(TEST_OUT)
	grep -F '4 cuvinte -> $(TEST_DIR)/a.txt' $(TEST_OUT)
	grep -F '3 cuvinte -> $(TEST_DIR)/sub/b.txt' $(TEST_OUT)
	grep -F '8.50 caractere/linie -> $(TEST_DIR)/a.txt' $(TEST_OUT)
	grep -F '4.50 caractere/linie -> $(TEST_DIR)/sub/b.txt' $(TEST_OUT)
	grep -F '$(TEST_DIR)/a.txt -> patru (5 caractere)' $(TEST_OUT)
	grep -F '$(TEST_DIR)/sub/b.txt -> abcde (5 caractere)' $(TEST_OUT)
	@echo "Testele au trecut."

clean-test:
	rm -rf $(TEST_DIR) $(TEST_OUT)

clean: clean-test
	rm -f $(TARGET)
