// gshd — a tiny network shell for the Goggles 3, a second control path next to adbd.
// Listens on TCP (default 5556, all interfaces: Wi-Fi when DJI's streaming mode has it up,
// and the USB network rndis0). Each connection gets /system/bin/sh with stdin/stdout/stderr
// on the socket. It never touches adbd (restarting adbd kills USB adb on this unit).
//
//   gshd [port]        daemonises: own session, leaves adbd's cgroup, logs to
//                      /data/local/tmp/gshd/gshd.log (flash, survives restarts; small)
// PC client: gsh.py (run "cmd" / push / pull). No authentication: tester's home network only.
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define DIR "/data/local/tmp/gshd"
#define LOG DIR "/gshd.log"

static void logf_(const char *fmt, ...) {
    struct stat st;
    FILE *f = fopen(LOG, (stat(LOG, &st) == 0 && st.st_size > 64 * 1024) ? "w" : "a");
    if (!f) return;
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d [%d] ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
            tm.tm_hour, tm.tm_min, tm.tm_sec, getpid());
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}

int main(int argc, char **argv) {
    int port = argc > 1 ? atoi(argv[1]) : 5556;
    mkdir(DIR, 0755);
    if (fork() > 0) return 0;              // parent returns to the adb shell at once
    setsid();
    int cg = open("/acct/cgroup.procs", O_WRONLY);   // leave adbd's cgroup
    if (cg >= 0) { dprintf(cg, "%d\n", getpid()); close(cg); }
    int dn = open("/dev/null", O_RDWR);
    if (dn >= 0) { dup2(dn, 0); dup2(dn, 1); dup2(dn, 2); if (dn > 2) close(dn); }
    signal(SIGCHLD, SIG_IGN);              // no zombies
    signal(SIGPIPE, SIG_IGN);

    int s = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = INADDR_ANY };
    if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 8)) {
        logf_("bind/listen on %d failed: %s", port, strerror(errno));
        return 1;
    }
    logf_("listening on TCP %d", port);
    for (;;) {
        struct sockaddr_in c; socklen_t cl = sizeof c;
        int fd = accept(s, (struct sockaddr *)&c, &cl);
        if (fd < 0) { if (errno == EINTR) continue; logf_("accept: %s", strerror(errno)); sleep(1); continue; }
        logf_("connection from %s", inet_ntoa(c.sin_addr));
        if (fork() == 0) {
            close(s);
            // First line selects the mode: "SH", "PUT <path>", "GET <path>".
            // Read it byte by byte so nothing after it is consumed here.
            char line[1024]; size_t n = 0; char ch;
            while (n < sizeof line - 1 && read(fd, &ch, 1) == 1 && ch != '\n') line[n++] = ch;
            line[n] = 0;
            if (!strncmp(line, "PUT ", 4)) {
                int out = open(line + 4, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                long total = 0; char buf[65536]; ssize_t r;
                int err = errno;
                if (out >= 0) { while ((r = read(fd, buf, sizeof buf)) > 0) { if (write(out, buf, r) != r) break; total += r; } close(out); }
                else { while (read(fd, buf, sizeof buf) > 0) {} }   // drain so the reply isn't lost to a TCP reset
                if (out >= 0) dprintf(fd, "OK %ld\n", total);
                else dprintf(fd, "ERR open %s\n", strerror(err));
                logf_("PUT %s %ld bytes", line + 4, total);
                _exit(out >= 0 ? 0 : 1);
            }
            if (!strncmp(line, "GET ", 4)) {
                int in = open(line + 4, O_RDONLY);
                long total = 0; char buf[65536]; ssize_t r;
                if (in >= 0) { while ((r = read(in, buf, sizeof buf)) > 0) { if (write(fd, buf, r) != r) break; total += r; } close(in); }
                logf_("GET %s %ld bytes%s", line + 4, total, in < 0 ? " (open failed)" : "");
                _exit(in >= 0 ? 0 : 1);
            }
            dup2(fd, 0); dup2(fd, 1); dup2(fd, 2);   // "SH" (or anything else): a shell
            if (fd > 2) close(fd);
            execl("/system/bin/sh", "sh", (char *)NULL);
            _exit(127);
        }
        close(fd);
    }
}
