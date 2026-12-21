#ifndef DB_H
#define DB_H

#include "table.h"

// Open a database and restore its persisted row count.
// Return NULL on failure.
Table* db_open(const char* filename);

// Persist database contents and release all owned resources.
// Return true on success, or false if persistence fails.
// The Table is released regardless of the result.
bool db_close(Table* table);

#endif  //