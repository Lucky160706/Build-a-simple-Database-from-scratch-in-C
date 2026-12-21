#ifndef META_COMMAND_H
#define META_COMMAND_H

#include "input_buffer.h"
#include "table.h"

typedef enum {
  META_COMMAND_SUCCESS,
  META_COMMAND_EXIT,
  META_COMMAND_UNRECOGNIZED_COMMAND,
} MetaCommandResult;

// Process a meta-command (a command beginning with '.') stored in the input
// buffer.
//
// Returns the corresponding MetaCommandResult to inform the caller
// whether to continue execution, terminate the session, or report
// an unrecognized command.
MetaCommandResult do_meta_command(InputBuffer* input_buffer,
                                  const Table* table);

#endif