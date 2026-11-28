#!/usr/bin/env bash

# Solar Calculator - Docker Tests

IMAGE="${1:-solar:1.0}"

PASSED=0
FAILED=0

# Check whether the Docker image exists
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "ERROR: Docker image $IMAGE not found."
    exit 2
fi

# Test successful calculations
check_output() {
    local name="$1"
    local expected="$2"
    shift 2

    local output

    if output=$(docker run --rm "$IMAGE" "$@" 2>&1); then
        if [[ "$output" == *"$expected"* ]]; then
            echo "PASS: $name"
            ((PASSED+=1))
        else
            echo "FAIL: $name"
            echo "Expected: $expected"
            ((FAILED+=1))
        fi
    else
        echo "FAIL: $name - container returned an error"
        ((FAILED+=1))
    fi
}

# Test inputs that must be rejected
check_failure() {
    local name="$1"
    shift

    if docker run --rm "$IMAGE" "$@" >/dev/null 2>&1; then
        echo "FAIL: $name - invalid input was accepted"
        ((FAILED+=1))
    else
        echo "PASS: $name"
        ((PASSED+=1))
    fi
}

echo "=================================="
echo "SOLAR CALCULATOR DOCKER TESTS"
echo "=================================="

# Test 1: Standard calculation
check_output "Standard solar capacity" \
'"installed_capacity_kwp": 4.800000' \
12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

# Test 2: Daily energy production
check_output "Daily production calculation" \
'"daily_production_kwh": 18.360000' \
12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

# Test 3: Zero sunlight
check_output "Zero sunlight handling" \
'"daily_production_kwh": 0.000000' \
12 400 0 85 15 70 0.30 0 8000 0 50 20 0.5 2

# Test 4: Maximum system performance
check_output "100 percent system performance" \
'"daily_production_kwh": 21.600000' \
12 400 4.5 100 15 70 0.30 0 8000 0 50 20 0.5 2

# Test 5: Reject zero panels
check_failure "Reject zero panels" \
0 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

# Test 6: Reject invalid efficiency
check_failure "Reject efficiency above 100 percent" \
12 400 4.5 101 15 70 0.30 0 8000 0 50 20 0.5 2

# Test 7: Reject invalid subsidy
check_failure "Reject subsidy above installation cost" \
12 400 4.5 85 15 70 0.30 0 8000 9000 50 20 0.5 2

# Test 8: Reject missing arguments
check_failure "Reject missing arguments" 12 400 4.5

echo "=================================="
echo "RESULT: $PASSED PASSED / $FAILED FAILED"
echo "=================================="

if [ "$FAILED" -eq 0 ]; then
    echo "ALL TESTS PASSED!"
    exit 0
else
    echo "SOME TESTS FAILED!"
    exit 1
fi