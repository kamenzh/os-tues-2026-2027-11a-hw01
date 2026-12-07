#define _FILE_OFFSET_BITS 64

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

enum { BLOCK_SIZE = 4096, LINE_COUNT = 10 };

static void report_error(const char *program, const char *before_path,
                         const char *path, const char *after_path, int error) {
  const char *parts[] = {program, ": ", before_path, "'", path, "'",
                         after_path, ": ", strerror(error), "\n"};

  for (size_t i = 0; i < sizeof parts / sizeof parts[0]; ++i) {
    fwrite(parts[i], 1, strlen(parts[i]), stderr);
  }
}

static ssize_t read_retry(int fd, void *buffer, size_t size) {
  ssize_t count;
  do {
    count = read(fd, buffer, size);
  } while (count < 0 && errno == EINTR);
  return count;
}

static int write_all(const char *buffer, size_t size) {
  while (size > 0) {
    ssize_t count = write(STDOUT_FILENO, buffer, size);
    if (count < 0 && errno == EINTR) {
      continue;
    }
    if (count <= 0) {
      if (count == 0) {
        errno = EIO;
      }
      return -1;
    }
    buffer += count;
    size -= (size_t)count;
  }
  return 0;
}

static int read_block(int fd, char *buffer, size_t size) {
  size_t used = 0;
  while (used < size) {
    ssize_t count = read_retry(fd, buffer + used, size - used);
    if (count <= 0) {
      if (count == 0) {
        errno = EIO;
      }
      return -1;
    }
    used += (size_t)count;
  }
  return 0;
}

static off_t tail_start(int fd) {
  struct stat info;
  if (fstat(fd, &info) == -1) {
    return -1;
  }
  if (S_ISDIR(info.st_mode)) {
    errno = EISDIR;
    return -1;
  }

  off_t end = lseek(fd, 0, SEEK_END);
  if (end == -1) {
    return -1;
  }

  char buffer[BLOCK_SIZE];
  int lines = 0;
  for (off_t pos = end; pos > 0;) {
    size_t size = pos < BLOCK_SIZE ? (size_t)pos : BLOCK_SIZE;
    pos -= (off_t)size;
    if (lseek(fd, pos, SEEK_SET) == -1 || read_block(fd, buffer, size) == -1) {
      return -1;
    }

    for (size_t i = size; i > 0; --i) {
      off_t after_newline = pos + (off_t)i;
      /* A newline at EOF terminates the last line. */
      if (buffer[i - 1] == '\n' && after_newline != end &&
          ++lines == LINE_COUNT) {
        return after_newline;
      }
    }
  }
  return 0;
}

static int write_header(const char *path, int separate) {
  if ((separate && write_all("\n", 1) == -1) ||
      write_all("==> ", sizeof "==> " - 1) == -1 ||
      write_all(path, strlen(path)) == -1 ||
      write_all(" <==\n", sizeof " <==\n" - 1) == -1) {
    return -1;
  }
  return 0;
}

static int print_tail(int fd, const char *program, const char *path,
                      int show_header, int *printed_header) {
  off_t start = tail_start(fd);
  if (start == -1 || lseek(fd, start, SEEK_SET) == -1) {
    report_error(program, "error reading ", path, "", errno);
    return -1;
  }

  if (show_header) {
    if (write_header(path, *printed_header) == -1) {
      report_error(program, "error writing ", "standard output", "", errno);
      return -1;
    }
    *printed_header = 1;
  }

  char buffer[BLOCK_SIZE];
  for (;;) {
    ssize_t count = read_retry(fd, buffer, sizeof buffer);
    if (count == 0) {
      return 0;
    }
    if (count < 0) {
      report_error(program, "error reading ", path, "", errno);
      return -1;
    }
    if (write_all(buffer, (size_t)count) == -1) {
      report_error(program, "error writing ", "standard output", "", errno);
      return -1;
    }
  }
}

int main(int argc, char const *argv[]) {
  int failed = 0;
  int printed_header = 0;
  for (int i = 1; i < argc; ++i) {
    const char *path = argv[i];
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
      report_error(argv[0], "cannot open ", path, " for reading", errno);
      failed = 1;
      continue;
    }

    if (print_tail(fd, argv[0], path, argc > 2, &printed_header) == -1) {
      failed = 1;
    }
    if (close(fd) == -1) {
      report_error(argv[0], "error closing ", path, "", errno);
      failed = 1;
    }
  }
  return failed;
}
