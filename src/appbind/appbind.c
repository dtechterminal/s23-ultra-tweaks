// SPDX-License-Identifier: GPL-2.0
/*
 * appbind - bind one file over a path inside one app's mount namespace only (fancam).
 *
 * My FanCam's engine (the S25 Ultra's libmediacontextanalyzer, which Video Editor loads) opens Samsung's SNAP
 * client /system/lib64/libsnap_aidl.snap.samsung.so. On the S23 that client reaches a SNAP runtime (v22.11.30) that
 * can't read the S25's models, so the module puts its own stand-in (files/libsnap_aidl-snaptfl.so, src/snaptfl) at
 * that path - but only for Video Editor: the camera, Gallery, com.samsung.cmh and other SNAP users must keep the
 * real client. Video Editor's own native library folder doesn't help: the engine resolves the client in the system
 * namespace (seen on an S918U1: the real client's constructor ran in Video Editor with the stand-in in its folder).
 * The client isn't preloaded by zygote; each process loads it when it first needs it, so binding the stand-in over
 * the path in that process's mount namespace right after it starts is enough.
 *
 * How (like hidemnt): watch process events (kernel proc connector); when a process whose name is <package> and whose
 * app id (real uid % 100000, so every Android user) is <app id> appears, fork a child that enters its mount namespace (never init's or our own), makes the mount that holds <target> a
 * slave there (so the bind can't propagate back to init's namespace and every other app), binds <source> over
 * <target> and makes the bind read-only. Then the daemon checks, in init's namespace, that <target> is still the
 * original file. If it isn't (the bind leaked), it detaches it there and exits rather than change the whole phone.
 * Already-running processes are swept at startup and whenever events were dropped.
 *
 * The name alone isn't enough: any app can call one of its processes <package> (android:process), so the uid that
 * Android gave <package> (pm list packages -U, passed in by tweaks.sh) must match too.
 *
 *   appbind daemon <package> <app id> <source> <target>
 *   appbind once <package> <app id> <pid> <source> <target>     the bind for one process, now (same checks)
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sched.h>
#include <signal.h>
#include <errno.h>
#include <libgen.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <linux/netlink.h>
#include <linux/connector.h>
#include <linux/cn_proc.h>

static const char *g_pkg, *g_src, *g_dst;
static long g_appid = -1;			/* <package>'s app id: its uid without the Android user (uid % 100000) */
static struct stat g_src_st, g_dst_st;	/* the source file, and the target as init's namespace shows it */

static int proc_name(int pid, char *out, size_t n)
{
	char p[64];
	snprintf(p, sizeof(p), "/proc/%d/cmdline", pid);
	int fd = open(p, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	ssize_t r = read(fd, out, n - 1);
	close(fd);
	if (r <= 0)
		return -1;
	out[r] = '\0';		/* NUL-separated; the first token is the process name */
	return 0;
}

/* the process's real uid (first field of "Uid:" in /proc/<pid>/status), or -1 */
static long proc_uid(int pid)
{
	char p[64], line[256];
	snprintf(p, sizeof(p), "/proc/%d/status", pid);
	FILE *f = fopen(p, "re");
	if (!f)
		return -1;
	long uid = -1;
	while (fgets(line, sizeof(line), f))
		if (strncmp(line, "Uid:", 4) == 0) {
			uid = strtol(line + 4, NULL, 10);
			break;
		}
	fclose(f);
	return uid;
}

static int same_file(const struct stat *a, const struct stat *b)
{
	return a->st_ino == b->st_ino && a->st_dev == b->st_dev;
}

/* what <target> is in pid's mount namespace: 1 the source already, 0 something else, -1 unknown */
static int bound_in(int pid)
{
	char p[4200];
	struct stat st;
	snprintf(p, sizeof(p), "/proc/%d/root%s", pid, g_dst);
	if (stat(p, &st) != 0)
		return -1;
	return same_file(&st, &g_src_st) ? 1 : 0;
}

/* in the child: enter pid's mount namespace and bind. 0 done, 1 skipped, -1 failed */
static int bind_in(int pid)
{
	char p[64];
	snprintf(p, sizeof(p), "/proc/%d/ns/mnt", pid);
	int fd = open(p, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	struct stat ns, ns1, nsme;
	if (fstat(fd, &ns) != 0 || stat("/proc/1/ns/mnt", &ns1) != 0 || stat("/proc/self/ns/mnt", &nsme) != 0 ||
	    same_file(&ns, &ns1) || same_file(&ns, &nsme)) {
		close(fd);
		return 1;	/* init's (or our) namespace: a bind here would reach every app */
	}
	if (setns(fd, CLONE_NEWNS) != 0) {
		close(fd);
		return -1;
	}
	close(fd);
	/* The bind's parent mount: the one on <target>'s folder if that is a mount point (the module's overlay on
	 * /system/lib64), else the root. Made a slave here, the new bind doesn't propagate to its peers outside. */
	char dir[4096];
	snprintf(dir, sizeof(dir), "%s", g_dst);
	char *d = dirname(dir);
	if (mount(NULL, d, NULL, MS_SLAVE, NULL) != 0 && mount(NULL, "/", NULL, MS_SLAVE, NULL) != 0)
		return -1;
	if (mount(g_src, g_dst, NULL, MS_BIND, NULL) != 0)
		return -1;
	mount(NULL, g_dst, NULL, MS_REMOUNT | MS_BIND | MS_RDONLY, NULL);	/* best effort */
	return 0;
}

/* the target as init's namespace (ours) shows it must still be the original; if the bind got here, undo it and stop */
static void guard(void)
{
	struct stat st;
	if (stat(g_dst, &st) == 0 && same_file(&st, &g_dst_st))
		return;
	umount2(g_dst, MNT_DETACH);
	fprintf(stderr, "appbind: %s changed outside %s's namespace; undone, stopping\n", g_dst, g_pkg);
	exit(2);
}

static void bind_fork(int pid)
{
	if (bound_in(pid) != 0)
		return;		/* already bound, or gone */
	pid_t c = fork();
	if (c == 0) {
		int r = bind_in(pid);
		_exit(r < 0 ? 1 : 0);
	} else if (c > 0) {
		int st;
		waitpid(c, &st, 0);
		if (WIFEXITED(st) && WEXITSTATUS(st) == 1)
			fprintf(stderr, "appbind: couldn't bind %s in pid %d\n", g_dst, pid);
	}
	guard();
}

/* <package> by name AND by uid: another app can give its process the same name, not the same uid */
static int is_target(int pid)
{
	char name[256];
	if (proc_name(pid, name, sizeof(name)) != 0 || strcmp(name, g_pkg) != 0)
		return 0;
	long uid = proc_uid(pid);
	return uid >= 10000 && uid % 100000 == g_appid;
}

/* <app id> as given: an app's (10000..99999), or <uid> of any Android user reduced to it */
static int set_appid(const char *a)
{
	char *end;
	long v = strtol(a, &end, 10);
	if (*a == '\0' || *end != '\0' || v < 10000) {
		fprintf(stderr, "appbind: bad app id %s\n", a);
		return -1;
	}
	g_appid = v % 100000;
	return g_appid >= 10000 ? 0 : -1;
}

static void sweep(void)
{
	DIR *d = opendir("/proc");
	if (!d)
		return;
	struct dirent *e;
	while ((e = readdir(d))) {
		int pid = atoi(e->d_name);
		if (pid > 0 && is_target(pid))
			bind_fork(pid);
	}
	closedir(d);
}

static int open_proc_socket(void)
{
	int s = socket(PF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_CONNECTOR);
	if (s < 0)
		return -1;
	int rcv = 4 << 20;
	if (setsockopt(s, SOL_SOCKET, SO_RCVBUFFORCE, &rcv, sizeof(rcv)) != 0)
		setsockopt(s, SOL_SOCKET, SO_RCVBUF, &rcv, sizeof(rcv));
	struct sockaddr_nl addr = { .nl_family = AF_NETLINK, .nl_pid = 0, .nl_groups = CN_IDX_PROC };
	if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
		close(s);
		return -1;
	}
	struct {
		struct nlmsghdr nlh;
		struct cn_msg cn;
		enum proc_cn_mcast_op op;
	} __attribute__((packed)) sub = {0};
	sub.nlh.nlmsg_len = sizeof(sub);
	sub.nlh.nlmsg_type = NLMSG_DONE;
	sub.nlh.nlmsg_pid = (unsigned)getpid();
	sub.cn.id.idx = CN_IDX_PROC;
	sub.cn.id.val = CN_VAL_PROC;
	sub.cn.len = sizeof(enum proc_cn_mcast_op);
	sub.op = PROC_CN_MCAST_LISTEN;
	if (send(s, &sub, sizeof(sub), 0) != (ssize_t)sizeof(sub)) {
		close(s);
		return -1;
	}
	return s;
}

static int daemon_loop(void)
{
	int ofd = open("/proc/self/oom_score_adj", O_WRONLY | O_CLOEXEC);
	if (ofd >= 0) {
		if (write(ofd, "-1000", 5) < 0) { /* best effort */ }
		close(ofd);
	}
	int s = open_proc_socket();
	if (s < 0) {
		perror("appbind: process events");
		return 1;
	}
	sweep();
	char buf[4096];
	for (;;) {
		ssize_t len = recv(s, buf, sizeof(buf), 0);
		if (len < 0 && errno == EINTR)
			continue;
		if (len < 0 && errno == ENOBUFS) {	/* events dropped: catch up */
			sweep();
			continue;
		}
		if (len <= 0) {
			close(s);
			while ((s = open_proc_socket()) < 0)
				sleep(5);
			sweep();
			continue;
		}
		for (struct nlmsghdr *nlh = (struct nlmsghdr *)buf; NLMSG_OK(nlh, (unsigned)len);
		     nlh = NLMSG_NEXT(nlh, len)) {
			if (nlh->nlmsg_type != NLMSG_DONE)
				continue;
			struct cn_msg *cn = (struct cn_msg *)NLMSG_DATA(nlh);
			struct proc_event *ev = (struct proc_event *)cn->data;
			int pid;
			if (ev->what == PROC_EVENT_COMM)	/* the app's name was just set (zygote specialization) */
				pid = ev->event_data.comm.process_pid;
			else
				continue;
			if (pid > 0 && is_target(pid))
				bind_fork(pid);
		}
	}
}

static int setup(const char *src, const char *dst)
{
	g_src = src;
	g_dst = dst;
	if (stat(src, &g_src_st) != 0 || !S_ISREG(g_src_st.st_mode)) {
		fprintf(stderr, "appbind: no file %s\n", src);
		return -1;
	}
	if (stat(dst, &g_dst_st) != 0 || !S_ISREG(g_dst_st.st_mode)) {
		fprintf(stderr, "appbind: no file %s\n", dst);
		return -1;
	}
	if (same_file(&g_src_st, &g_dst_st)) {
		fprintf(stderr, "appbind: %s is already bound in this namespace; not starting\n", dst);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	signal(SIGCHLD, SIG_DFL);
	if (argc == 6 && strcmp(argv[1], "daemon") == 0) {
		g_pkg = argv[2];
		if (set_appid(argv[3]) != 0 || setup(argv[4], argv[5]) != 0)
			return 1;
		return daemon_loop();
	}
	if (argc == 7 && strcmp(argv[1], "once") == 0) {
		g_pkg = argv[2];
		if (set_appid(argv[3]) != 0 || setup(argv[5], argv[6]) != 0)
			return 1;
		int pid = atoi(argv[4]);
		if (pid <= 0 || !is_target(pid)) {
			fprintf(stderr, "appbind: pid %d isn't %s (name and uid %ld)\n", pid, g_pkg, g_appid);
			return 1;
		}
		if (bound_in(pid) == 1) {
			printf("appbind: already bound in pid %d\n", pid);
			return 0;
		}
		pid_t c = fork();
		if (c == 0)
			_exit(bind_in(pid) < 0 ? 1 : 0);
		int st;
		waitpid(c, &st, 0);
		guard();
		printf("appbind: %s in pid %d: %s\n", g_dst, pid, bound_in(pid) == 1 ? "bound" : "not bound");
		return bound_in(pid) == 1 ? 0 : 1;
	}
	fprintf(stderr, "usage: %s daemon <package> <app id> <source> <target> | once <package> <app id> <pid> <source> <target>\n", argv[0]);
	return 2;
}
