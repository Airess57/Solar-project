#!/usr/bin/env bash
# Start server.py first, then run: bash ./test-web.sh
set -u
base_url="${BASE_URL:-http://127.0.0.1:8000}"
base_url="${base_url%/}"
passed=0
failed=0

# Git Bash on Windows may use the Python launcher instead of python3.
for cmd in python3 python py; do
    python_cmd=("$cmd")
    if [[ "$cmd" == py ]]; then python_cmd+=(-3); fi
    if "${python_cmd[@]}" -c 'import sys; sys.exit(sys.version_info.major != 3)' 2>/dev/null; then
        break
    fi
    python_cmd=()
done
if (( ${#python_cmd[@]} == 0 )); then
    echo "Python 3 is required to check JSON responses." >&2
    exit 1
fi

body=$(mktemp) || exit 1
trap 'rm -f "$body"' EXIT

request() {
    local path=$1
    shift
    : > "$body"
    status=$(curl -sS --connect-timeout 5 --max-time 40 -o "$body" \
        -w '%{http_code}' "$@" "$base_url$path") || status=000
}

calculate() {
    request /api/calculate -H 'Content-Type: application/json' --data "$1"
}

# Vary panel power and performance ratio without changing the other inputs.
payload() {
    printf '{"panel_count":12,"panel_power_w":%s,"peak_sun_hours":4.5,"performance_ratio_pct":%s,"daily_household_demand_kwh":15,"self_consumption_pct":70,"electricity_price":0.30,"export_tariff":0,"installation_cost":8000,"subsidy":0,"annual_maintenance":50,"analysis_years":20,"annual_degradation_pct":0.5,"annual_price_increase_pct":2}' "$1" "$2"
}

# Parse JSON first. For example, 4.8 and 4.800000 are the same number.
json_matches() {
    "${python_cmd[@]}" -c '
import json, sys
key, expected = sys.argv[1:]
try:
    data = json.load(sys.stdin)
    value = data[key]
except (ValueError, KeyError, TypeError):
    sys.exit(1)
if key == "ok":
    valid = value is True
elif key == "error":
    valid = data.get("ok") is False and isinstance(value, str) and expected in value
else:
    valid = type(value) in (int, float) and value == float(expected)
sys.exit(0 if valid else 1)
' "$1" "$2" < "$body"
}

check() {
    local name=$1 code=$2 field=$3 expected=$4
    if [[ "$status" == "$code" ]] && {
        if [[ "$field" == html ]]; then
            grep -Fq -- "$expected" "$body"
        else
            json_matches "$field" "$expected"
        fi
    }; then
        echo "PASS: $name"
        passed=$((passed + 1))
    else
        echo "FAIL: $name - HTTP $status (expected HTTP $code, $field = $expected)"
        cat "$body"
        printf '\n'
        failed=$((failed + 1))
    fi
}

echo "=================================="
echo "SOLAR WEBSITE INTEGRATION TESTS"
echo "=================================="
request /
check "Homepage loads" 200 html "Solar Energy Analyzer"

calculate "$(payload 400 85)"
check "Standard calculation" 200 ok true
# 12 x 400 W / 1000 = 4.8 kWp. 4.8 x 4.5 x 0.85 x 365 = 6701.4 kWh.
check "Installed capacity calculation" 200 installed_capacity_kwp 4.8
check "Annual production calculation" 200 annual_production_kwh 6701.4

calculate "$(payload 400 101)"
check "Reject invalid performance ratio" 400 error "Performance ratio must be between 0 and 100 percent."
calculate "$(payload 6000 85)"
check "Reject excessive panel power" 400 error "Panel power must be greater than 0 and no more than 5000 watts."
calculate '{}'
check "Reject missing parameters" 400 error "Missing required parameters."
request /unknown
check "Unknown route returns 404" 404 html "Error code: 404"

echo "=================================="
echo "RESULT: $passed PASSED / $failed FAILED"
echo "=================================="
if (( failed > 0 )); then
    echo "SOME WEBSITE TESTS FAILED!"
    exit 1
fi
echo "ALL WEBSITE TESTS PASSED!"
