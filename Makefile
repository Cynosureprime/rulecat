# Compiler and flags
CC = gcc
CFLAGS = -Wall -Wextra -O2
LDFLAGS = -lm

# Target executable
TARGET = rulecat

# Source files
SRCS = main.c \
       analysis.c \
       generation.c \
       modelIO.c \
       rule_ops.c \
       m_twist.c

# Object files
OBJS = $(SRCS:.c=.o)

# Header files
HEADERS = types.h \
          analysis.h \
          rule_ops.h \
          rulecat.h \
          modelIO.h \
          m_twist.h

# Default target
all: $(TARGET)

# Link object files to create executable
$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) $(LDFLAGS)

# Compile source files to object files
%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	rm -f $(OBJS) $(TARGET)

# Clean and rebuild
rebuild: clean all

# Install (optional - adjust path as needed)
install: $(TARGET)
	install -m 755 $(TARGET) /usr/local/bin/

# Uninstall
uninstall:
	rm -f /usr/local/bin/$(TARGET)

# Debug build
debug: CFLAGS += -g -DDEBUG
debug: clean $(TARGET)

# Static analysis (requires cppcheck)
check:
	cppcheck --enable=all --suppress=missingIncludeSystem $(SRCS)

# Help target
help:
	@echo "Available targets:"
	@echo "  all (default) - Build the project"
	@echo "  clean         - Remove build artifacts"
	@echo "  rebuild       - Clean and rebuild"
	@echo "  debug         - Build with debug symbols"
	@echo "  install       - Install to /usr/local/bin"
	@echo "  uninstall     - Remove from /usr/local/bin"
	@echo "  check         - Run static analysis"
	@echo "  help          - Show this help message"

.PHONY: all clean rebuild install uninstall debug check help