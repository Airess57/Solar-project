import json
import os
import subprocess
import time
from threading import Lock
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent
HOST = os.environ.get("HOST", "127.0.0.1")

stats = {"ok": 0, "error": 0, "seconds": 0.0}
stats_lock = Lock()

FIELDS = [
    "panel_count",
    "panel_power_w",
    "peak_sun_hours",
    "performance_ratio_pct",
    "daily_household_demand_kwh",
    "self_consumption_pct",
    "electricity_price",
    "export_tariff",
    "installation_cost",
    "subsidy",
    "annual_maintenance",
    "analysis_years",
    "annual_degradation_pct",
    "annual_price_increase_pct",
]


class SolarHandler(BaseHTTPRequestHandler):

    def send_json(self, status, data):
        elapsed = time.perf_counter() - self.calculation_start
        result = "ok" if status == 200 and data.get("ok") is True else "error"

        with stats_lock:
            stats[result] += 1
            stats["seconds"] += elapsed

        body = json.dumps(data).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "null")
        self.end_headers()
        self.wfile.write(body)

    def show_metrics(self):
        with stats_lock:
            ok = stats["ok"]
            error = stats["error"]
            seconds = stats["seconds"]

        body = (
            "# HELP solar_calculations_total Number of calculation requests.\n"
            "# TYPE solar_calculations_total counter\n"
            f'solar_calculations_total{{result="ok"}} {ok}\n'
            f'solar_calculations_total{{result="error"}} {error}\n'
            "# HELP solar_calculation_seconds Calculation request duration.\n"
            "# TYPE solar_calculation_seconds summary\n"
            f"solar_calculation_seconds_sum {seconds:.6f}\n"
            f"solar_calculation_seconds_count {ok + error}\n"
        ).encode("utf-8")

        self.send_response(200)
        self.send_header(
            "Content-Type",
            "text/plain; version=0.0.4; charset=utf-8"
        )
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/metrics":
            self.show_metrics()
            return

        if self.path not in ("/", "/index.html"):
            self.send_error(404)
            return

        page = (ROOT / "templates" / "index.html").read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(page)))
        self.end_headers()
        self.wfile.write(page)

    def do_POST(self):
        if self.path != "/api/calculate":
            self.send_error(404)
            return

        self.calculation_start = time.perf_counter()

        try:
            length = int(self.headers.get("Content-Length", 0))
            if length <= 0 or length > 10000:
                raise ValueError("Invalid request size.")

            data = json.loads(self.rfile.read(length))

            if not isinstance(data, dict):
                raise ValueError("Expected a JSON object.")

            if any(field not in data for field in FIELDS):
                raise ValueError("Missing required parameters.")

            values = [data[field] for field in FIELDS]

            for value in values:
                if isinstance(value, bool):
                    raise ValueError("Boolean values are not accepted.")
                float(value)

            if int(float(values[0])) != float(values[0]):
                raise ValueError("Panel count must be an integer.")

            if int(float(values[11])) != float(values[11]):
                raise ValueError("Analysis years must be an integer.")

            args = [str(value) for value in values]

            result = subprocess.run(
                ["docker", "run", "--rm", "solar:1.0"] + args,
                capture_output=True,
                text=True,
                timeout=30
            )

            if result.returncode != 0:
                self.send_json(400, {
                    "ok": False,
                    "error": result.stderr.strip()
                })
                return

            output = json.loads(result.stdout)
            self.send_json(200, output)

        except (ValueError, TypeError, KeyError) as error:
            self.send_json(400, {
                "ok": False,
                "error": str(error)
            })

        except subprocess.TimeoutExpired:
            self.send_json(504, {
                "ok": False,
                "error": "Calculation timed out."
            })

        except json.JSONDecodeError:
            self.send_json(500, {
                "ok": False,
                "error": "Invalid JSON response from calculator."
            })

        except OSError as error:
            self.send_json(500, {
                "ok": False,
                "error": f"Backend error: {error}"
            })


if __name__ == "__main__":
    server = ThreadingHTTPServer((HOST, 8000), SolarHandler)
    print("Solar server running at http://127.0.0.1:8000")
    server.serve_forever()