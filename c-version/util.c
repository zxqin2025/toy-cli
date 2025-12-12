#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>

/*
 * Copy src to string dst of size siz.
 * At most (siz-1) characters will be copied.
 * Always NUL terminates(unless size == 0).
 * Returns strlen(src); if retval >= siz, trunction occurred.
 *
 * Usage: Commonly, param siz we use the storage size of dst.
 */
size_t strlcpy(char *dst, const char *src,
               const size_t siz /* dst_capacity */) {
  char *d = dst;
  const char *s = src;
  size_t n = siz;

  /* Copy as many bytes as will fit */
  if (0 != n && (--n) != 0) {
    do {
      if (0 == (*d++ = *s++)) {
        break;
      }
    } while (--n != 0);
  }

  /* Not enough room in dst, add NUL and traverse rest of src */
  if (0 == n) {
    if (0 != siz) {
      *d = '\0'; /* Nul-terminate dst */
    }
    while (*s++) {
      // s++;
    }
  }

  return (s - src - 1); /* count dose not include NULL */
}

#if 0
size_t mstrlcpy(char *dst, const char *src, const size_t siz /* dst_capacity */) {
  const size_t slen = strlen(src);

  if (0 == siz) {
    return slen;
  }
  if (1 == siz) {
    dst[0] = '\0';
    return slen;
  }

  const size_t max_copy_len = siz - 1; /* the storage size for dst */
  const size_t copy_len = (slen > max_copy_len) ? max_copy_len : slen;

  memcpy(dst, src, copy_len);
  dst[copy_len] = '\0';

  return slen;
}
#endif

#define MAX_ARGS 256

/*
 * Return: number of argument.
 * Param argv will be set, end with NULL.
 */
static int parse_line(char *line, char *argv[]) {
  int argc = 0;

  while (argc < MAX_ARGS) {
    /* skip any white spaces */
    while ((*line == ' ') || (*line == '\t')) {
      ++line;
    }

    /* end of line, no more args */
    if (*line == '\0') {
      argv[argc] = NULL;
      return argc;
    }

    /* begin of argument string */
    argv[argc++] = line;

    /* find end of string */
    while (*line && (*line != ' ') && (*line != '\t')) {
      ++line;
    }

    /* end of line, no more args */
    if (*line == '\0') {
      argv[argc] = NULL;
      return argc;
    }

    /* terminate current arg */
    *line = '\0';
  }
  printf("** Too many args (max %d) **: %s\n", MAX_ARGS, __func__);
  return -1;
}

int run_execv(const char *appname, char *const argv[], bool b_wait,
              bool b_interruptable) {
  int status = 0;
  pid_t pid;

  pid = fork();
  if (pid < 0) {
    printf("fork %s error: %m\n", appname);
    return -1;
  }

  if (pid == 0) {
    if (b_interruptable) {
      signal(SIGINT, SIG_DFL);
    }

    // close_extra_fds()
    if (execv(appname, argv) < 0) {
      printf("execv %s error: %m\n", appname);
      exit(-1);
    }
    /* after execv, exit automatically */
  }

  if (b_wait) {
    int ret = waitpid(pid, &status, 0);
    if (ret < 0) {
      printf("waitpid %s pid %d error: %m\n", appname, pid);
      return -1;
    } else {
      return status;
    }
  }

  return 0;
}

/*
 * b_wait: whether the parent process should wait for the child process exit.
 * b_interruptable: whether the child process can be interrupt, (child set the
 * SIGINT to SIG_DFL).
 */
int run_shellcmd(const char *pathname, const char *cmd, bool b_wait,
                 bool b_interruptable) {
  char *argv[MAX_ARGS + 1] = {0};
  char buf[strlen(cmd) + 1];

  strlcpy(buf, cmd, sizeof(buf));
  parse_line(buf, argv);
  return run_execv(pathname, argv, b_wait, b_interruptable);
}
