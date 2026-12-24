#ifndef DB_H
#define DB_H

#include "table.h"

// Open or create a database and initialize its Table.
//
// Parameters:
//   - filename: The path to the database file.
//
// Requires:
//   - filename points to a valid null-terminated string.
//
// Modifies:
//   - The database file, if created.
//   - Allocates a Table, Pager, and required pages.
//
// Ensures:
//   - Returns an initialized Table on success.
//       - Restores the row count from metadata.
//       - Initializes an empty root leaf for a new database.
//       - Validates the root node for an existing database.
//   - Returns NULL on failure and releases allocated resources.
Table* db_open(const char* filename);

// Save the database contents and release its resources.
//
// Parameters:
//   - table: The database table to close.
//
// Requires:
//   - table is NULL or points to a live Table returned by db_open().
//
// Modifies:
//   - The database file.
//   - Releases the Table, Pager, and cached pages.
//
// Ensures:
//   - Returns true if all pages and metadata are successfully
//     written and synchronized to disk.
//   - Returns false if table is NULL or persistence fails.
//   - Releases the Table regardless of the persistence result.
//   - On failure, the database file may be partially updated.
bool db_close(Table* table);

#endif  // DB_H