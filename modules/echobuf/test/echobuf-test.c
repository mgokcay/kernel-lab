// SPDX-License-Identifier: GPL-2.0-only
/*
 * Exercise /dev/echobuf: read/write/lseek semantics and every ioctl.
 * Prints one line per check and exits non-zero if any check fails.
 *
 *   echobuf-test [DEVICE]          default DEVICE: /dev/echobuf
 */

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "../echobuf.h"

static int failures;

static void check(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static struct echobuf_stats get_stats(int fd)
{
	struct echobuf_stats st = { 0 };

	if (ioctl(fd, ECHOBUF_IOC_GET_STATS, &st))
		perror("ECHOBUF_IOC_GET_STATS");
	return st;
}

int main(int argc, char **argv)
{
	const char *dev = argc > 1 ? argv[1] : "/dev/echobuf";
	static char big[8192];
	struct echobuf_stats st;
	char buf[64];
	__u32 len;
	ssize_t n;
	int fd;

	fd = open(dev, O_RDWR | O_TRUNC);
	if (fd < 0) {
		perror(dev);
		return 1;
	}

	check(ioctl(fd, ECHOBUF_IOC_CLEAR) == 0, "CLEAR succeeds");
	st = get_stats(fd);
	check(st.len == 0 && st.bytes_read == 0 && st.bytes_written == 0,
	      "empty after CLEAR");

	check(write(fd, "hello", 5) == 5, "write 5 bytes");
	check(lseek(fd, 0, SEEK_SET) == 0, "lseek to 0");
	n = read(fd, buf, sizeof(buf));
	check(n == 5 && !memcmp(buf, "hello", 5), "read back \"hello\"");
	check(read(fd, buf, sizeof(buf)) == 0, "read at end returns 0 (EOF)");
	check(lseek(fd, 0, SEEK_END) == 5, "SEEK_END is the data length");

	st = get_stats(fd);
	check(st.len == 5 && st.size == 4096, "stats: len 5, size 4096");
	check(st.bytes_read == 5 && st.bytes_written == 5,
	      "stats: 5 bytes read, 5 written");

	len = 3;
	check(ioctl(fd, ECHOBUF_IOC_SET_LEN, &len) == 0, "SET_LEN 3");
	n = pread(fd, buf, sizeof(buf), 0);
	check(n == 3 && !memcmp(buf, "hel", 3), "truncated to \"hel\"");

	len = 6;
	check(ioctl(fd, ECHOBUF_IOC_SET_LEN, &len) == 0, "SET_LEN 6");
	n = pread(fd, buf, sizeof(buf), 0);
	check(n == 6 && !memcmp(buf, "hel\0\0\0", 6),
	      "extended with zero bytes, no stale \"lo\"");

	len = 4097;
	check(ioctl(fd, ECHOBUF_IOC_SET_LEN, &len) == -1 && errno == EINVAL,
	      "SET_LEN beyond capacity fails with EINVAL");

	check(ioctl(fd, ECHOBUF_IOC_CLEAR) == 0, "CLEAR again");
	check(lseek(fd, 0, SEEK_SET) == 0, "lseek to 0");
	memset(big, 'x', sizeof(big));
	check(write(fd, big, sizeof(big)) == 4096,
	      "8 KiB write is cut short at 4096 bytes");
	check(write(fd, "y", 1) == -1 && errno == ENOSPC,
	      "write when full fails with ENOSPC");

	check(ioctl(fd, _IO(ECHOBUF_IOC_MAGIC, 0x7f)) == -1 && errno == ENOTTY,
	      "unknown ioctl fails with ENOTTY");
	close(fd);

	fd = open(dev, O_WRONLY | O_TRUNC);
	check(fd >= 0 && write(fd, "ab", 2) == 2, "O_TRUNC open, write \"ab\"");
	close(fd);
	fd = open(dev, O_WRONLY | O_APPEND);
	check(fd >= 0 && write(fd, "cd", 2) == 2, "O_APPEND open, write \"cd\"");
	close(fd);
	fd = open(dev, O_RDONLY);
	n = read(fd, buf, sizeof(buf));
	check(n == 4 && !memcmp(buf, "abcd", 4), "read back \"abcd\"");
	close(fd);

	printf("%s: %d failure(s)\n", failures ? "FAILED" : "OK", failures);
	return failures ? 1 : 0;
}
