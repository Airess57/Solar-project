CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror
LDLIBS = -lm

.PHONY: all test clean

all: solar_calculator

solar_calculator: solar_calculator.c
	$(CC) $(CFLAGS) solar_calculator.c $(LDLIBS) -o solar_calculator

test_solar: test_solar.c solar_calculator.c
	$(CC) $(CFLAGS) test_solar.c $(LDLIBS) -o test_solar

test: test_solar
	./test_solar

clean:
	rm -f solar_calculator test_solar
