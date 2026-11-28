# Solar Energy Potential & Savings Analyzer

**Stage 1: C calculation engine**

This repository starter contains the first implementation stage of the course project. It is not the complete Docker/Kubernetes/web application yet.

## What the C program calculates

The program estimates:

- installed solar capacity (kWp)
- daily and annual solar electricity production
- annual household electricity demand
- solar electricity used directly by the household
- surplus solar electricity and remaining grid demand
- household energy coverage
- first-year electricity savings and export revenue
- annual net benefit after maintenance
- investment payback period over a selected number of years
- cumulative financial result over the analysis period

The program uses values entered by the user. It does not retrieve live weather, electricity prices or equipment specifications.

## Files in this stage

- `solar_calculator.c` — calculation engine and command-line interface
- `test_solar.c` — C unit tests for the calculation functions

## Build the calculator

With GCC installed, run:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror solar_calculator.c -lm -o solar_calculator
```

On Windows with MinGW GCC, use this command in PowerShell or the VS Code terminal:

```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror solar_calculator.c -lm -o solar_calculator.exe
```

## Run the example

The calculator expects 14 arguments in this exact order:

1. `panels`
2. `panel_watts`
3. `sun_hours`
4. `performance_pct`
5. `daily_demand_kwh`
6. `self_consumption_pct`
7. `electricity_price_eur_per_kwh`
8. `export_tariff_eur_per_kwh`
9. `installation_cost_eur`
10. `subsidy_eur`
11. `annual_maintenance_eur`
12. `analysis_years`
13. `annual_degradation_pct`
14. `annual_price_increase_pct`

Example:

```bash
./solar_calculator 12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2
```

The program prints one JSON object. Later, the Python server can pass these same arguments to `docker run` and parse the JSON response.

Windows PowerShell example:

```powershell
.\solar_calculator.exe 12 400 4.5 85 15 70 0.30 0 8000 0 50 20 0.5 2
```

## Run the C unit tests

Compile the test program:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror test_solar.c -lm -o test_solar
```

Run it:

```bash
./test_solar
```

Windows PowerShell build and run:

```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror test_solar.c -lm -o test_solar.exe
.\test_solar.exe
```

The tests cover normal calculations, edge cases, input validation and financial projection logic.

## Calculation assumptions

- One year is treated as 365 days.
- Peak sun hours are a user-provided daily average.
- The performance ratio represents combined system losses.
- The self-consumption percentage is the assumed share of solar production used directly, capped at household demand.
- Household demand is treated as constant throughout the projection.
- Solar production decreases annually according to the degradation percentage.
- The electricity purchase price increases annually according to the user-provided percentage.
- The export tariff and annual maintenance cost remain constant.
- The payback period is estimated by linear interpolation within the year in which cumulative cash flow becomes non-negative.
- If payback is not reached during the selected period, the JSON output reports `payback_reached: false` and `payback_years: null`.

These are simplified educational assumptions, not a professional engineering or financial forecast.

## Next implementation stages

1. Align the file layout and build process with the professor's reference repository.
2. Add Dockerfile and container-based Bash tests.
3. Add Kubernetes Job and CronJob manifests.
4. Add GitHub Actions workflows.
5. Add the Python server and HTML interface.
6. Expand the README with the complete architecture, execution steps and explanations.
