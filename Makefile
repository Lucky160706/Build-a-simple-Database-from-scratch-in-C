
CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Werror -Wswitch-enum -g -O0

TARGET = db

OBJS = main.o pager.o file_utils.o input_buffer.o meta_command.o statement.o row.o table.o db.o cursor.o btree.o

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

main.o: main.c input_buffer.h meta_command.h statement.h table.h db.h
	$(CC) $(CFLAGS) -c main.c

input_buffer.o: input_buffer.c input_buffer.h
	$(CC) $(CFLAGS) -c input_buffer.c

meta_command.o: meta_command.c meta_command.h btree.h statement.h
	$(CC) $(CFLAGS) -c meta_command.c

statement.o: statement.c statement.h input_buffer.h row.h table.h btree.h cursor.h pager.h
	$(CC) $(CFLAGS) -c statement.c

row.o: row.c row.h
	$(CC) $(CFLAGS) -c row.c

pager.o: pager.c pager.h file_utils.h
	$(CC) $(CFLAGS) -c pager.c

file_utils.o: file_utils.c file_utils.h pager.h
	$(CC) $(CFLAGS) -c file_utils.c

table.o: table.c table.h pager.h row.h btree.h
	$(CC) $(CFLAGS) -c table.c

cursor.o: cursor.c cursor.h table.h pager.h btree.h
	$(CC) $(CFLAGS) -c cursor.c

btree.o: btree.c btree.h pager.h row.h
	$(CC) $(CFLAGS) -c btree.c

db.o: db.c db.h table.h pager.h btree.h
	$(CC) $(CFLAGS) -c db.c

.PHONY: clean

clean:
	rm -f $(OBJS) $(TARGET)
