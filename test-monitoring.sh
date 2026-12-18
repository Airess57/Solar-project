#!/usr/bin/env bash
set -euo pipefail

if python -c 'import sys; sys.exit(sys.version_info.major != 3)' 2>/dev/null; then
    PYTHON=python
else
    PYTHON=python3
fi

"$PYTHON" -u - <<'PY'
import json
import time
from urllib.request import urlopen, Request
from urllib.parse import urlencode
from urllib.error import HTTPError

SITE = "http://127.0.0.1:8000"
PROM = "http://127.0.0.1:9090"
GRAFANA = "http://127.0.0.1:3000"

OK = 'solar_calculations_total{result="ok"}'
ERROR = 'solar_calculations_total{result="error"}'
COUNT = "solar_calculation_seconds_count"
SUM = "solar_calculation_seconds_sum"

def get_json(url):
    with urlopen(url, timeout=5) as response:
        return json.load(response)

def metrics():
    with urlopen(SITE + "/metrics", timeout=5) as response:
        lines = response.read().decode().splitlines()

    return {
        line.split()[0]: float(line.split()[1])
        for line in lines if line and not line.startswith("#")
    }

def calculate(payload):
    request = Request(
        SITE + "/api/calculate",
        data=json.dumps(payload).encode(),
        headers={"Content-Type": "application/json"},
        method="POST"
    )

    try:
        with urlopen(request, timeout=40) as response:
            return response.status, json.load(response)
    except HTTPError as error:
        return error.code, json.load(error)

def query(url, expression):
    data = get_json(url + "?" + urlencode({"query": expression}))
    assert data["status"] == "success"
    result = data["data"]["result"]
    assert len(result) == 1, "Expected one Prometheus time series"
    return float(result[0]["value"][1])

def wait_for(name, check):
    for attempt in range(60):
        try:
            if check():
                print("PASS:", name)
                return
        except (OSError, ValueError, KeyError, AssertionError) as error:
            last_error = str(error)
        else:
            last_error = "Condition not satisfied"
        time.sleep(1)

    raise RuntimeError(name + ": " + last_error)

print("SOLAR MONITORING INTEGRATION TESTS")

before = metrics()
assert all(key in before for key in (OK, ERROR, COUNT, SUM))
print("PASS: Metrics endpoint")

payload = {
    "panel_count": 12,
    "panel_power_w": 400,
    "peak_sun_hours": 4.5,
    "performance_ratio_pct": 85,
    "daily_household_demand_kwh": 15,
    "self_consumption_pct": 70,
    "electricity_price": 0.30,
    "export_tariff": 0,
    "installation_cost": 8000,
    "subsidy": 0,
    "annual_maintenance": 50,
    "analysis_years": 20,
    "annual_degradation_pct": 0.5,
    "annual_price_increase_pct": 2
}

status, response = calculate(payload)
assert status == 200 and response["ok"] is True

status, response = calculate({})
assert status == 400 and response["ok"] is False

after = metrics()

assert after[OK] == before[OK] + 1
print("PASS: Successful calculation counter")

assert after[ERROR] == before[ERROR] + 1
print("PASS: Failed calculation counter")

assert after[COUNT] == before[COUNT] + 2 and after[SUM] >= before[SUM]
print("PASS: Calculation timing")

wait_for("Prometheus target is UP", lambda:
    query(PROM + "/api/v1/query", 'up{job="solar-website"}') == 1)

wait_for("Prometheus collects counters", lambda:
    query(PROM + "/api/v1/query", OK) == after[OK] and
    query(PROM + "/api/v1/query", ERROR) == after[ERROR])

def alert_rules_loaded():
    groups = get_json(PROM + "/api/v1/rules")["data"]["groups"]
    names = {rule["name"] for group in groups for rule in group["rules"]}
    return {
        "SolarWebsiteDown",
        "SolarManyErrors",
        "SolarSlowCalculation"
    } <= names

wait_for("All three alert rules are loaded", alert_rules_loaded)

wait_for("Grafana is healthy", lambda:
    get_json(GRAFANA + "/api/health")["database"] == "ok")

wait_for("Grafana dashboard is loaded", lambda:
    get_json(GRAFANA + "/api/dashboards/uid/solar-monitoring")
        ["dashboard"]["title"] == "Solar Energy Analyzer")

wait_for("Grafana can query Prometheus", lambda:
    query(GRAFANA + "/api/datasources/proxy/uid/solar-prometheus/api/v1/query",
          'up{job="solar-website"}') == 1)

print("ALL 10 MONITORING TESTS PASSED!")
PY