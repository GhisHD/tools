#define main test_fixture_main
#include "main.c"
#undef main
#include <assert.h>
#include <sys/socket.h>

int main(void)
{
	int fds[2];
	assert(socketpair(AF_UNIX, SOCK_STREAM, 0, fds) == 0);
	assert(read_until(fds[0], "$", 5) == NULL && errno == ETIMEDOUT);
	assert(send_line(fds[1], "lsusb") == 0);
	assert(!strcmp(read_until(fds[0], "\n", 100), "lsusb"));
	assert(send_line(fds[1], "a\r\nb$next$") == 0);
	assert(!strcmp(read_until(fds[0], "$", 100), "a\nb"));
	assert(!strcmp(read_until(fds[0], "$", 100), "next"));
	assert(!strcmp(read_until(fds[0], "\n", 100), ""));
	char data[OUTPUT_LIMIT + 1];
	memset(data, 'a', sizeof(data));
	data[OUTPUT_LIMIT-1] = '$';
	assert(send_bytes(fds[1], data, OUTPUT_LIMIT) == 0);
	char *full = read_until(fds[0], "$", 3000);
	assert(full && strlen(full) == OUTPUT_LIMIT - 1);
	data[OUTPUT_LIMIT-1] = 'a';
	assert(send_bytes(fds[1], data, OUTPUT_LIMIT) == 0);
	assert(read_until(fds[0], "$", 3000) == NULL && errno == EMSGSIZE);
	close(fds[1]);
	assert(read_until(fds[0], "$", 100) == NULL);
	close(fds[0]);
	const struct test_case exact = {"info", "ok\n", NULL};
	assert(check_response(&exact, "info\nok\n") == 0);
	assert(check_response(&exact, "ok\n") == 0);
	assert(check_response(&exact, "") != 0);
	assert(check_response(&exact, "wrong") != 0);
	assert(lsusb_test("Device 1") == 0);
	assert(lsusb_test("Device 1 Device 2") != 0);
	puts("serial fixture tests passed");
	return 0;
}
