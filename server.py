
import json
import subprocess
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent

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
        body = json.dumps(data).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", "null")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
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
    server = ThreadingHTTPServer(("127.0.0.1", 8000), SolarHandler)
    print("Solar server running at http://127.0.0.1:8000")
    server.serve_forever()
