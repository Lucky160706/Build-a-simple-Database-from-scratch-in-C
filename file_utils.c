#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include "table.h"

off_t get_file_length(int fd) {
  struct stat file_stat;
  if (fstat(fd, &file_stat) == -1) {
    return -1;
  }

  return file_stat.st_size;
}

bool seek_to_page(int fd, uint32_t page_num) {
  off_t offset = lseek(fd, (off_t)page_num * PAGE_SIZE, SEEK_SET);

  return offset != -1;
}

bool read_page(int fd, uint32_t page_num, void* page_buffer) {
  if (!seek_to_page(fd, page_num)) {
    return false;
  }

  size_t total_read = 0;
  ssize_t bytes_read;

  while (total_read < PAGE_SIZE) {
    bytes_read = read(fd, (unsigned char*)page_buffer + total_read,
                      PAGE_SIZE - total_read);

    if (bytes_read == -1) {
      if (errno != EINTR) {
        // A real error happened, so return an error result.
        perror("read");
        return false;
      }
      // EINTR happened, so do nothing and retry
      continue;
    } else if (bytes_read == 0) {
      // EOF reached, so stop reading.
      break;
    }

    total_read += (size_t)bytes_read;
  }

  // Return true if read all the page
  return total_read == PAGE_SIZE;
}

bool write_page(int fd, uint32_t page_num, const void* page_buffer) {
  if (!seek_to_page(fd, page_num)) {
    return false;
  }

  size_t total_written = 0;
  ssize_t bytes_written;

  while (total_written < PAGE_SIZE) {
    bytes_written = write(fd, (const unsigned char*)page_buffer + total_written,
                          PAGE_SIZE - total_written);

    if (bytes_written == -1) {
      if (errno != EINTR) {
        // A real error happened, so return an error result.
        perror("write");
        return false;
      }
      // EINTR happened, so do nothing and retry
      continue;
    } else if (bytes_written == 0) {
      // EOF reached, so stop reading.
      break;
    }

    total_written += (size_t)bytes_written;
  }

  return total_written == PAGE_SIZE;
}
