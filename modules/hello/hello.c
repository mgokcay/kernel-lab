// SPDX-License-Identifier: GPL-2.0-only
/*
 * Minimal out-of-tree module: prints a greeting on load and on unload.
 *
 * The "name" and "repeat" parameters can be set at load time
 * (insmod hello.ko name=qemu repeat=2) and read back under
 * /sys/module/hello/parameters/.
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/init.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/printk.h>

static char *name = "world";
module_param(name, charp, 0444);
MODULE_PARM_DESC(name, "Who to greet (default: world)");

static unsigned int repeat = 1;
module_param(repeat, uint, 0444);
MODULE_PARM_DESC(repeat, "How many greetings to print on load (default: 1)");

static int __init hello_init(void)
{
	unsigned int i;

	for (i = 0; i < repeat; i++)
		pr_info("hello, %s (%u/%u)\n", name, i + 1, repeat);

	return 0;
}

static void __exit hello_exit(void)
{
	pr_info("goodbye, %s\n", name);
}

module_init(hello_init);
module_exit(hello_exit);

MODULE_DESCRIPTION("Hello world example module");
MODULE_LICENSE("GPL");
