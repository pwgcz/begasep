CC			= gcc
CFLAGS	= -Wall -Wextra -g
TARGET	= server
SRCS			= server.c config.c logs.c libproto.c client.c

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS)

.PHONY: clean
clean:
	rm -f $(TARGET)
