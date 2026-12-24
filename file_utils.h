#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>

// Retrieve the total size of the file in bytes.
//
// Parameters:
//   - fd: The database file descriptor.
//
// Requires:
//   - fd refers to an open database file.
//
// Modifies:
//   - May change the file offset.
//
// Ensures:
//   - Returns the file size in bytes.
//   - Returns -1 on failure.
off_t get_file_length(int fd);

// Move the file offset to the beginning of a physical page.
//
// Parameters:
//   - fd: The database file descriptor.
//   - page_num: Zero-based physical page number.
//
// Requires:
//   - fd refers to an open, seekable file.
//   - The page offset fits within off_t.
//
// Modifies:
//   - The file offset.
//
// Ensures:
//   - Returns true if the file offset is set to page_num * PAGE_SIZE.
//   - Returns false on failure.
bool seek_to_page(int fd, uint32_t page_num);

// Read a complete physical page from the file.
//
// Parameters:
//   - fd: The database file descriptor.
//   - page_num: Zero-based physical page number.
//   - page_buffer: The destination buffer for the page contents.
//
// Requires:
//   - fd refers to an open, readable database file.
//   - The page offset fits within off_t.
//   - page_buffer points to at least PAGE_SIZE writable bytes.
//
// Modifies:
//   - The file offset and page_buffer.
//
// Ensures:
//   - Returns true if PAGE_SIZE bytes are successfully read.
//   - Returns false on failure.
//   - On failure, page_buffer may be partially modified.
bool read_page(int fd, uint32_t page_num, void* page_buffer);

// Write a complete page from the provided buffer to the file.
//
// Parameters:
//   - fd: The database file descriptor.
//   - page_num: Zero-based physical page number.
//   - page_buffer: The source buffer containing the page contents.
//
// Requires:
//   - fd refers to an open, writable database file.
//   - The page offset fits within off_t.
//   - page_buffer contains at least PAGE_SIZE readable bytes.
//
// Modifies:
//   - The file offset and file contents.
//
// Ensures:
//   - Returns true if PAGE_SIZE bytes are successfully written.
//   - Returns false on failure.
//   - The file may grow if the page extends beyond its current size.
//   - On failure, the file may be partially modified.
bool write_page(int fd, uint32_t page_num, const void* page_buffer);
