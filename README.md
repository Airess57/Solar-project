
# Solar Energy Analyzer

A course project for Software Development and Operation at Constructor University.

## About

This application estimates solar energy production, electricity savings and investment payback. It also shows whether the investment results in a profit or a loss.

The calculations are written in C, and the website uses Python, HTML, CSS and JavaScript.

## Architecture
[![Architecture diagram of airess57/solar-project](https://gitdiagram.com/airess57/solar-project/diagram.png)](https://gitdiagram.com/airess57/solar-project?utm_source=readme&utm_medium=picture)

The browser sends input values to the Python server. The server runs the C calculator in Docker and sends the JSON results back to the website.

## Requirements

- Git and Docker Desktop
- Python 3
- GCC and Make (for local compilation)
- kubectl and Minikube or kind
- Bash, curl and jq

Clone the repository:

```bash
git clone https://github.com/Airess57/Solar-project.git
cd Solar-project
```

## Level 1 - C Calculator

The calculator uses 14 input parameters, including panel count, sunlight hours, electricity price, installation cost and analysis period.

Build and run:

```bash
make
./solar_calculator 12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2
```

Example results:

| Result | Value |
|---|---:|
| Installed capacity | 4.8 kWp |
| Annual production | 6701.4 kWh |
| Energy coverage | 85.68% |
| Payback | 5.68 years |
| Net result after 20 years | €23509.77 |

Solar panel degradation and electricity price increase are examples of exponential decay and growth. The payback works like a refund calculation, where the annual benefit gradually covers the initial investment.

Run unit tests:

```bash
make test
```

The Makefile handles compilation, unit testing and cleaning build files.

## Level 2 - Docker

The Dockerfile compiles the C program and copies the binary into a minimal runtime image.

Build and run:

```bash
docker build -t solar:1.0 .
docker run --rm solar:1.0 12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2
```

Run the integration tests:

```bash
bash ./test.sh solar:1.0
```

The tests use jq to check JSON values, invalid inputs, financial loss and payback.

## Level 3 - Kubernetes

Start Minikube and load the Docker image:

```bash
minikube start --driver=docker
minikube image load solar:1.0
kubectl get nodes
```

| File | Purpose |
|---|---|
| Job.yaml | Runs one calculation |
| Job-bad.yaml | Tests invalid input |
| Job-multiple.yaml | Runs two calculations in parallel |
| CronJob.yaml | Runs a calculation every 5 minutes |
| metrics-patch.json | Fixes local metrics-server certificate issues |

Run the Jobs:

```bash
kubectl apply -f Job.yaml
kubectl apply -f Job-bad.yaml
kubectl apply -f Job-multiple.yaml
kubectl get jobs
```

Check the output after the Jobs finish:

```bash
kubectl logs job/solar-calculation-job
kubectl logs job/solar-invalid-job
```

The invalid Job should fail because its panel power exceeds the allowed limit.

Run the CronJob:

```bash
kubectl apply -f CronJob.yaml
kubectl create job solar-manual --from=cronjob/solar-scheduled-calculation
kubectl wait --for=condition=complete job/solar-manual --timeout=90s
kubectl logs job/solar-manual
```

For resource monitoring in Minikube:

```bash
minikube addons enable metrics-server
kubectl top nodes
kubectl top pods
```

If local certificate errors occur:

```bash
kubectl patch deployment metrics-server -n kube-system --patch-file metrics-patch.json
```

This patch disables kubelet certificate verification for local development.

Clean up:

```bash
kubectl delete -f Job.yaml -f Job-bad.yaml -f Job-multiple.yaml -f CronJob.yaml
kubectl delete job solar-manual
```

## Level 4 - Website

Build the image and start the Python server:

```bash
docker build -t solar:1.0 .
python server.py
```

Open http://localhost:8000.

The website displays the main calculation results. Positive results are shown in green, financial losses in red and break-even results in yellow.

Keep the server running and test the website in another terminal:

```bash
bash ./test-web.sh
```

## Level 5 - Monitoring

Start the server so Prometheus can access it:

```bash
HOST=0.0.0.0 python server.py
```

In another terminal:

```bash
docker compose up -d
```

| Service | Address |
|---|---|
| Website | http://localhost:8000 |
| Metrics | http://localhost:8000/metrics |
| Prometheus | http://localhost:9090 |
| Grafana | http://localhost:3000/d/solar-monitoring |

Prometheus collects metrics every five seconds. Grafana displays website status, successful and failed calculations, and calculation time.

The alert rules detect website downtime, frequent errors and slow calculations.

Run monitoring tests:

```bash
bash ./test-monitoring.sh
```

Stop the monitoring services:

```bash
docker compose down
```

## Level 6 - GitHub Actions

| Workflow | Purpose |
|---|---|
| ci.yml | Lint, C tests, Docker tests, Kubernetes tests and image publishing |
| ci-website.yml | Website integration tests |
| ci-monitoring.yml | Monitoring configuration and integration tests |

The tested Docker image is published to `ghcr.io/airess57/solar-project`.

[View GitHub Actions results](https://github.com/Airess57/Solar-project/actions)

## Testing

| Test | Cases |
|---|---:|
| C unit tests | 20 |
| Docker tests | 12 |
| Website tests | 8 |
| Monitoring tests | 10 |
| Total | 50 |

Kubernetes Jobs are tested separately.

## Limitations

The calculations are based on user inputs, not live weather or electricity prices. The financial results are estimates.

## Author

Amin Rustemov

Constructor University - Computer Science
