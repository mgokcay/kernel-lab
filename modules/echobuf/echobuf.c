// SPDX-License-Identifier: GPL-2.0-only
/*
 * echobuf: a misc character device that keeps what is written to it.
 *
 * /dev/echobuf behaves like a small file of at most ECHOBUF_SIZE bytes:
 * write() stores data at the file position, read() returns it, lseek()
 * moves within it. Opening with O_TRUNC empties it and O_APPEND writes
 * at its end. The ioctls in echobuf.h clear it, resize it and report
 * statistics. There is one buffer, shared by every open file.
 *
 * debugfs (/sys/kernel/debug/echobuf/):
 *   state        length, counters and a hex dump of the buffer
 *   fail_writes  when set (Y/1), every write() fails with -EIO, to
 *                exercise the error path in user space
 *
 * pr_debug() traces open, read, write and ioctl; enable it with dynamic
 * debug, e.g. echobuf.dyndbg=+p on insmod/modprobe.
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/debugfs.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/minmax.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/printk.h>
#include <linux/seq_file.h>
#include <linux/string.h>
#include <linux/uaccess.h>

#include "echobuf.h"

#define ECHOBUF_SIZE	4096

/*
 * Bytes from len up to ECHOBUF_SIZE are always zero, so growing the data
 * by SET_LEN or by a write past the end never exposes stale bytes.
 */
struct echobuf {
	struct mutex lock;	/* protects every field below */
	size_t len;
	u64 bytes_read;
	u64 bytes_written;
	char data[ECHOBUF_SIZE];
};

static struct echobuf eb;
static struct dentry *echobuf_debugfs;
static bool fail_writes;

static int echobuf_open(struct inode *inode, struct file *file)
{
	pr_debug("open, flags %#x\n", file->f_flags);

	if ((file->f_flags & O_TRUNC) && (file->f_mode & FMODE_WRITE)) {
		mutex_lock(&eb.lock);
		memset(eb.data, 0, eb.len);
		eb.len = 0;
		mutex_unlock(&eb.lock);
	}

	return 0;
}

static ssize_t echobuf_read(struct file *file, char __user *ubuf,
			    size_t count, loff_t *ppos)
{
	ssize_t ret;

	mutex_lock(&eb.lock);
	ret = simple_read_from_buffer(ubuf, count, ppos, eb.data, eb.len);
	if (ret > 0)
		eb.bytes_read += ret;
	mutex_unlock(&eb.lock);

	pr_debug("read %zu bytes, pos now %lld: %zd\n", count, *ppos, ret);
	return ret;
}

static ssize_t echobuf_write(struct file *file, const char __user *ubuf,
			     size_t count, loff_t *ppos)
{
	ssize_t ret;

	if (READ_ONCE(fail_writes)) {
		pr_debug("write %zu bytes: failing on request\n", count);
		return -EIO;
	}

	mutex_lock(&eb.lock);
	if (file->f_flags & O_APPEND)
		*ppos = eb.len;

	/* simple_write_to_buffer() returns 0 here, which would loop forever. */
	if (count && *ppos >= ECHOBUF_SIZE) {
		ret = -ENOSPC;
		goto out_unlock;
	}

	ret = simple_write_to_buffer(eb.data, ECHOBUF_SIZE, ppos, ubuf, count);
	if (ret > 0) {
		eb.len = max_t(size_t, eb.len, *ppos);
		eb.bytes_written += ret;
	}

out_unlock:
	mutex_unlock(&eb.lock);
	pr_debug("write %zu bytes, pos now %lld: %zd\n", count, *ppos, ret);
	return ret;
}

static loff_t echobuf_llseek(struct file *file, loff_t offset, int whence)
{
	loff_t ret;

	mutex_lock(&eb.lock);
	ret = generic_file_llseek_size(file, offset, whence, ECHOBUF_SIZE,
				       eb.len);
	mutex_unlock(&eb.lock);

	return ret;
}

static int echobuf_set_len(u32 __user *argp)
{
	u32 len;

	if (get_user(len, argp))
		return -EFAULT;
	if (len > ECHOBUF_SIZE)
		return -EINVAL;

	mutex_lock(&eb.lock);
	if (len < eb.len)
		memset(eb.data + len, 0, eb.len - len);
	eb.len = len;
	mutex_unlock(&eb.lock);

	return 0;
}

static int echobuf_get_stats(struct echobuf_stats __user *argp)
{
	struct echobuf_stats stats = { .size = ECHOBUF_SIZE };

	mutex_lock(&eb.lock);
	stats.len = eb.len;
	stats.bytes_read = eb.bytes_read;
	stats.bytes_written = eb.bytes_written;
	mutex_unlock(&eb.lock);

	if (copy_to_user(argp, &stats, sizeof(stats)))
		return -EFAULT;

	return 0;
}

static long echobuf_ioctl(struct file *file, unsigned int cmd,
			  unsigned long arg)
{
	void __user *argp = (void __user *)arg;

	pr_debug("ioctl %#x\n", cmd);

	switch (cmd) {
	case ECHOBUF_IOC_CLEAR:
		mutex_lock(&eb.lock);
		memset(eb.data, 0, eb.len);
		eb.len = 0;
		eb.bytes_read = 0;
		eb.bytes_written = 0;
		mutex_unlock(&eb.lock);
		return 0;
	case ECHOBUF_IOC_SET_LEN:
		return echobuf_set_len(argp);
	case ECHOBUF_IOC_GET_STATS:
		return echobuf_get_stats(argp);
	default:
		return -ENOTTY;
	}
}

static int echobuf_state_show(struct seq_file *s, void *unused)
{
	mutex_lock(&eb.lock);
	seq_printf(s, "len:           %zu\n", eb.len);
	seq_printf(s, "size:          %d\n", ECHOBUF_SIZE);
	seq_printf(s, "bytes_read:    %llu\n", eb.bytes_read);
	seq_printf(s, "bytes_written: %llu\n", eb.bytes_written);
	seq_hex_dump(s, "", DUMP_PREFIX_OFFSET, 16, 1, eb.data, eb.len, true);
	mutex_unlock(&eb.lock);

	return 0;
}
DEFINE_SHOW_ATTRIBUTE(echobuf_state);

/*
 * debugfs return values are not checked: debugfs is optional, and its
 * functions accept the error pointer a failed call returns.
 */
static void echobuf_debugfs_init(void)
{
	echobuf_debugfs = debugfs_create_dir("echobuf", NULL);
	debugfs_create_file("state", 0444, echobuf_debugfs, NULL,
			    &echobuf_state_fops);
	debugfs_create_bool("fail_writes", 0644, echobuf_debugfs, &fail_writes);
}

static const struct file_operations echobuf_fops = {
	.owner		= THIS_MODULE,
	.open		= echobuf_open,
	.read		= echobuf_read,
	.write		= echobuf_write,
	.llseek		= echobuf_llseek,
	.unlocked_ioctl	= echobuf_ioctl,
	.compat_ioctl	= compat_ptr_ioctl,
};

static struct miscdevice echobuf_misc = {
	.minor	= MISC_DYNAMIC_MINOR,
	.name	= "echobuf",
	.fops	= &echobuf_fops,
	.mode	= 0666,
};

static int __init echobuf_init(void)
{
	int ret;

	mutex_init(&eb.lock);

	ret = misc_register(&echobuf_misc);
	if (ret) {
		pr_err("failed to register misc device: %d\n", ret);
		return ret;
	}

	echobuf_debugfs_init();

	pr_info("registered /dev/%s, minor %d\n", echobuf_misc.name,
		echobuf_misc.minor);
	return 0;
}

static void __exit echobuf_exit(void)
{
	debugfs_remove(echobuf_debugfs);
	misc_deregister(&echobuf_misc);
}

module_init(echobuf_init);
module_exit(echobuf_exit);

MODULE_DESCRIPTION("Misc character device that echoes back what is written");
MODULE_LICENSE("GPL");
