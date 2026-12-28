#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define OUTPUT_LIMIT (64 * 1024)
#define TIMEOUT_MS 100000

static int64_t now_ms(void)
{
	struct timespec now;
	if (clock_gettime(CLOCK_MONOTONIC, &now) < 0)
		return -1;
	return (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static int ready(int fd, short events, int64_t deadline)
{
	struct pollfd port = { .fd = fd, .events = events };
	for (;;) {
		int64_t now = now_ms();
		if (now < 0)
			return -1;
		if (now >= deadline) {
			errno = ETIMEDOUT;
			return -1;
		}
		int rc = poll(&port, 1, (int)(deadline - now));
		if (rc > 0) {
			if (port.revents & events)
				return 0;
			errno = EIO;
			return -1;
		}
		if (rc < 0 && errno != EINTR)
			return -1;
	}
}

/* Stop exactly at the prompt so the next phase can read remaining input.
 * The size and the deadline apply to the entire exchange, including retries. */
static char *read_until(int fd, const char *prompt, int timeout_ms)
{
	static char output[OUTPUT_LIMIT + 1];
	size_t used = 0, len = strlen(prompt);
	int64_t start = now_ms();
	if (start < 0)
		return NULL;
	while (used < OUTPUT_LIMIT) {
		char ch;
		if (ready(fd, POLLIN, start + timeout_ms) < 0)
			return NULL;
		ssize_t n = read(fd, &ch, 1);
		if (n < 0 && (errno == EINTR || errno == EAGAIN))
			continue;
		if (n <= 0) {
			if (n == 0)
				errno = EPIPE;
			return NULL;
		}
		if (ch == '\r')
			continue;
		if (ch == '\0') {
			errno = EPROTO;
			return NULL;
		}
		output[used++] = ch;
		if (used >= len && !memcmp(output + used - len, prompt, len)) {
			output[used - len] = '\0';
			return output;
		}
	}
	errno = EMSGSIZE;
	return NULL;
}

static int send_bytes(int fd, const char *s, size_t remaining)
{
	int64_t start = now_ms();
	if (start < 0)
		return -1;
	while (remaining) {
		if (ready(fd, POLLOUT, start + TIMEOUT_MS) < 0)
			return -1;
		ssize_t n = write(fd, s, remaining);
		if (n < 0 && (errno == EINTR || errno == EAGAIN))
			continue;
		if (n <= 0) {
			if (!n)
				errno = EPIPE;
			return -1;
		}
		s += n;
		remaining -= (size_t)n;
	}
	return 0;
}

static int send_line(int fd, const char *s)
{
	if (send_bytes(fd, s, strlen(s)) < 0)
		return -1;
	return send_bytes(fd, "\n", 1);
}

static int serial_mode(int fd)
{
	struct pollfd ports[] = {{fd, POLLIN, 0}, {STDIN_FILENO, POLLIN, 0}};
	char buf[256];
	for (;;) {
		int rc = poll(ports, 2, -1);
		if (rc < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		for (int i = 0; i < 2; i++) {
			if (!ports[i].revents)
				continue;
			if (!(ports[i].revents & POLLIN))
				return (ports[i].revents & (POLLERR | POLLNVAL)) ? -1 : 0;
			ssize_t n = read(ports[i].fd, buf, sizeof(buf));
			if (n < 0 && (errno == EINTR || errno == EAGAIN))
				continue;
			if (n <= 0)
				return n < 0 ? -1 : 0;
			if (send_bytes(i ? fd : STDOUT_FILENO, buf, (size_t)n) < 0)
				return -1;
		}
	}
}

static int lsusb_test(const char *text)
{
	int devices = 0;
	for (const char *p = text; (p = strstr(p, "Device")) != NULL; p++)
		devices++;
	return devices == 1 ? 0 : -1;
}

struct test_case {
	const char *command;
	const char *expected;
	int (*check)(const char *);
};

static int check_response(const struct test_case *test, const char *output)
{
	/* Echo is optional. Only remove a complete command line when present. */
	size_t len = strlen(test->command);
	if (strncmp(output, test->command, len) == 0 && output[len] == '\n')
		output += len + 1;
	if (test->expected)
		return strcmp(output, test->expected);
	return test->check(output);
}

int main(void)
{
	static const struct test_case cases[] = {{"lsusb", NULL, lsusb_test}};
	const char *login = getenv("UUT_LOGIN"), *password = getenv("UUT_PASSWORD");
	if (!login || !*login || !password || strpbrk(login, "\r\n") || strpbrk(password, "\r\n")) {
		fputs("Set single-line UUT_LOGIN and UUT_PASSWORD for the local fixture.\n", stderr);
		return EXIT_FAILURE;
	}
	int fd = open("/dev/ttyAMA0", O_RDWR | O_NOCTTY | O_NONBLOCK);
	if (fd < 0) {
		perror("open /dev/ttyAMA0");
		return EXIT_FAILURE;
	}
	int failed = 0;
	if (!read_until(fd, "login:", TIMEOUT_MS) || send_line(fd, login) < 0 ||
	    !read_until(fd, "Password:", TIMEOUT_MS) || send_line(fd, password) < 0 ||
	    !read_until(fd, "$", TIMEOUT_MS))
		goto error;

	for (size_t i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
		if (send_line(fd, cases[i].command) < 0)
			goto error;
		char *output = read_until(fd, "$", TIMEOUT_MS);
		if (!output)
			goto error;
		int result = check_response(&cases[i], output);
		printf("TEST_RESULT: %s\n", result ? "FAILED" : "PASSED");
		fflush(stdout);
		failed |= result != 0;
	}
	if (serial_mode(fd) < 0)
		goto error;
	close(fd);
	return failed ? EXIT_FAILURE : EXIT_SUCCESS;
error:
	perror("serial exchange");
	close(fd);
	return EXIT_FAILURE;
}
