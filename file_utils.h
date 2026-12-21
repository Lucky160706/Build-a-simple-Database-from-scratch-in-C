#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>

// Return the file size in bytes, or -1 on failure
off_t get_file_length(int fd);

// Move the file offset to the beginning of the specified page.
// Retun true on success, or false on failure.
bool seek_to_page(int fd, uint32_t page_num);

// Read a complete page from the file into the provided buffer.
// Return true on success, or false on failure.
bool read_page(int fd, uint32_t page_num, void* page_buffer);

// Write a complete page from the provided buffer to the file.
// Return true on success, or false on failure.
bool write_page(int fd, uint32_t page_num, const void* page_buffer);
