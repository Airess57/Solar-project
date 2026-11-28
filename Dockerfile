# Stage 1: Compile the C application
FROM gcc:14.2 AS build

WORKDIR /app

COPY solar_calculator.c .

RUN gcc -std=c11 -Wall -Wextra -Wpedantic -Werror \
    -static -o solar_calculator solar_calculator.c -lm

# Stage 2: Create a minimal runtime image
FROM scratch

ARG VERSION=1.0

LABEL version="${VERSION}"

COPY --from=build /app/solar_calculator /solar_calculator

# Run as a non-root user
USER 65534:65534

# Execute the solar calculator
ENTRYPOINT ["/solar_calculator"]
