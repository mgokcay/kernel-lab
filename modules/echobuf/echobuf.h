/* SPDX-License-Identifier: GPL-2.0-only WITH Linux-syscall-note */
/*
 * User-space interface of the echobuf misc device (/dev/echobuf).
 * Included by the module and by user-space programs.
 */
#ifndef _ECHOBUF_H
#define _ECHOBUF_H

#include <linux/ioctl.h>
#include <linux/types.h>

/**
 * struct echobuf_stats - state returned by ECHOBUF_IOC_GET_STATS
 * @len:           bytes of data currently in the buffer
 * @size:          capacity of the buffer in bytes
 * @bytes_read:    bytes returned by read() since load or the last CLEAR
 * @bytes_written: bytes accepted by write() since load or the last CLEAR
 *
 * Every field is naturally aligned, so the layout is the same for 32-bit
 * and 64-bit callers.
 */
struct echobuf_stats {
	__u32 len;
	__u32 size;
	__u64 bytes_read;
	__u64 bytes_written;
};

/* 0xE1 is unused in Documentation/userspace-api/ioctl/ioctl-number.rst. */
#define ECHOBUF_IOC_MAGIC	0xE1

/* Empty the buffer and reset the counters. */
#define ECHOBUF_IOC_CLEAR	_IO(ECHOBUF_IOC_MAGIC, 0)
/* Truncate the data, or extend it with zero bytes, to the given length. */
#define ECHOBUF_IOC_SET_LEN	_IOW(ECHOBUF_IOC_MAGIC, 1, __u32)
/* Read the current state. */
#define ECHOBUF_IOC_GET_STATS	_IOR(ECHOBUF_IOC_MAGIC, 2, struct echobuf_stats)

#endif /* _ECHOBUF_H */
