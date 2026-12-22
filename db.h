#ifndef DB_H
#define DB_H

#include "btree.h"
#include "table.h"

// Open a database and initialize its root node if necessary.
// Return NULL if opening or initialization fails.
Table* db_open(const char* filename);

// Persist database contents and release all owned resources.
// Return true on success, or false if persistence fails.
// The Table is released regardless of the result.
bool db_close(Table* table);

#endif  //