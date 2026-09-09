/* SPDX-License-Identifier: GPL-2.0 */
/* Copyright (C) 2023 Veeam Software Group GmbH */

static int bdevfilter_set(struct ftrace_ops *ops, unsigned char *name);
static void bdevfilter_unset(struct ftrace_ops *ops);

static inline void __blkfilter_detach_disk(struct gendisk *disk)
{
#ifdef HAVE_DISK_PART_ITER
	struct disk_part_iter piter;
	struct hd_struct *part;
	struct block_device *bdev;

	disk_part_iter_init(&piter, disk, DISK_PITER_INCL_EMPTY);
	while ((part = disk_part_iter_next(&piter))) {
		bdev = bdget_disk(disk, part->partno);
		if (!bdev)
			continue;
		__blkfilter_detach(bdev->bd_dev, NULL, 0);
		bdput(bdev);
	}
	disk_part_iter_exit(&piter);
	bdev = bdget_disk(disk, 0);
	if (!bdev)
		return;
	__blkfilter_detach(bdev->bd_dev, NULL, 0);
	bdput(bdev);
#else
	struct block_device *part;
	unsigned long idx;

	xa_for_each_start(&disk->part_tbl, idx, part, 1)
		__blkfilter_detach(part->bd_dev, NULL, 0);
	__blkfilter_detach(disk->part0->bd_dev, NULL, 0);
#endif
}

/*
 * ftrace for the del_gendisk()
 */
#ifdef __clang__
static notrace __attribute__((disable_tail_calls))
#else
static notrace __attribute__((optimize("no-optimize-sibling-calls")))
#endif
void del_gendisk_handler(struct gendisk *disk)
{
	pr_debug("Mark disk '%s' dead\n", disk->disk_name);
	__blkfilter_detach_disk(disk);
	del_gendisk(disk);
	barrier();
}

static notrace void ftrace_handler_del_gendisk(
	unsigned long ip, unsigned long parent_ip, struct ftrace_ops *fops,
#ifdef HAVE_FTRACE_REGS
	struct ftrace_regs *fregs
#else
	struct pt_regs *regs
#endif
	)
{
	if (within_module(parent_ip, THIS_MODULE))
		return;

#if defined(HAVE_FTRACE_REGS_SET_INSTRUCTION_POINTER)
	ftrace_regs_set_instruction_pointer(fregs, (unsigned long)del_gendisk_handler);
#elif defined(HAVE_FTRACE_REGS)
	ftrace_instruction_pointer_set(fregs, (unsigned long)del_gendisk_handler);
#else
	instruction_pointer_set(regs, (unsigned long)del_gendisk_handler);
#endif
}

static struct ftrace_ops ops_del_gendisk = {
	.func = ftrace_handler_del_gendisk,
	.flags = FTRACE_OPS_FL_DYNAMIC |
		FTRACE_OPS_FL_SAVE_REGS |
		FTRACE_OPS_FL_IPMODIFY |
		FTRACE_OPS_FL_PERMANENT,
};

static inline int prepare_functions(unsigned long kernel_base)
{
	(void)(kernel_base);
	return 0;
}
static inline int set_functions(void)
{
	return bdevfilter_set(&ops_del_gendisk, "del_gendisk");;
}

static inline void unset_functions(void)
{
	bdevfilter_unset(&ops_del_gendisk);
}
