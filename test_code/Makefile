CFLAGS ?= -g -Wall -Wextra -Wpedantic

test_code: main.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $< $(LDFLAGS) $(LDLIBS)

.PHONY: check clean
check: test_serial
	./test_serial

test_serial: test_serial.c main.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $< $(LDFLAGS) $(LDLIBS)

clean:
	rm -f test_code test_serial
