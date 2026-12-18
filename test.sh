#!/usr/bin/env bash
IMAGE="${1:-solar:1.0}"
PASSED=0
FAILED=0

if ! command -v jq >/dev/null 2>&1; then
    echo "ERROR: jq is required to check JSON results."
    exit 2
fi

if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "ERROR: Docker image $IMAGE not found."
    exit 2
fi

# Check a JSON expression instead of comparing formatted text.
check_output() {
    local name="$1"
    local expression="$2"
    shift 2

    local output

    if output=$(docker run --rm "$IMAGE" "$@" 2>&1) &&
       printf '%s\n' "$output" | jq -e "$expression" >/dev/null; then
        echo "PASS: $name"
        ((PASSED+=1))
    else
        echo "FAIL: $name"
        echo "Expected: $expression"
        echo "$output"
        ((FAILED+=1))
    fi
}

# Check the application's exit code and error message.
check_failure() {
    local name="$1"
    local expected_status="$2"
    local expected_error="$3"
    shift 3

    local output status

    if output=$(docker run --rm "$IMAGE" "$@" 2>&1); then
        status=0
    else
        status=$?
    fi

    if [[ "$status" == "$expected_status" && "$output" == *"$expected_error"* ]]; then
        echo "PASS: $name"
        ((PASSED+=1))
    else
        echo "FAIL: $name (exit code $status, expected $expected_status)"
        echo "$output"
        ((FAILED+=1))
    fi
}

echo "=================================="
echo "SOLAR CALCULATOR DOCKER TESTS"
echo "=================================="

check_output "Standard solar capacity" \
'.ok == true and .installed_capacity_kwp == 4.8' \
12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

check_output "Daily production calculation" \
'.ok == true and .daily_production_kwh == 18.36' \
12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

check_output "Zero sunlight handling" \
'.ok == true and .daily_production_kwh == 0' \
12 400 0 85 15 70 0.30 0 8000 0 50 20 0.5 2

check_output "100 percent system performance" \
'.ok == true and .daily_production_kwh == 21.6' \
12 400 4.5 100 15 70 0.30 0 8000 0 50 20 0.5 2

check_output "Positive financial status" \
'.ok == true and .financial_status == "positive" and .payback_reached == true' \
12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

check_output "Payback not reached" \
'.ok == true and .payback_reached == false and .payback_years == null' \
12 400 4.5 85 15 70 0.30 0 1000000 0 50 20 0.5 2

check_output "Financial loss" \
'.ok == true and .financial_status == "loss" and .cumulative_net_result_eur < 0' \
12 400 0 85 15 70 0.30 0 8000 0 50 20 0.5 2

check_failure "Reject zero panels" 1 "not valid numbers or integers" \
0 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

check_failure "Reject decimal panel count" 1 "not valid numbers or integers" \
12.5 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2

check_failure "Reject efficiency above 100 percent" 2 "Performance ratio" \
12 400 4.5 101 15 70 0.30 0 8000 0 50 20 0.5 2

check_failure "Reject subsidy above installation cost" 2 "Subsidy must be" \
12 400 4.5 85 15 70 0.30 0 8000 9000 50 20 0.5 2

check_failure "Reject missing arguments" 1 "Usage:" 12 400 4.5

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