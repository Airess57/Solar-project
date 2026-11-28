/*
 * C unit tests for solar_calculator.c.
 *
 * Compile and run:
 *   gcc -std=c11 -Wall -Wextra -Wpedantic test_solar.c -lm -o test_solar
 *   ./test_solar
 */

#include <math.h>
#include <stdio.h>

#define SOLAR_CALCULATOR_NO_MAIN
#include "solar_calculator.c"

static int tests_passed = 0;
static int tests_failed = 0;

#define CHECK_TRUE(name, condition) do { \
    if (condition) { \
        printf("PASS: %s\n", name); \
        tests_passed++; \
    } else { \
        printf("FAIL: %s (condition was false)\n", name); \
        tests_failed++; \
    } \
} while (0)

#define CHECK_NEAR(name, actual, expected, tolerance) do { \
    double actual_value = (actual); \
    double expected_value = (expected); \
    if (fabs(actual_value - expected_value) <= (tolerance)) { \
        printf("PASS: %s\n", name); \
        tests_passed++; \
    } else { \
        printf("FAIL: %s (got %.8f, expected %.8f)\n", name, actual_value, expected_value); \
        tests_failed++; \
    } \
} while (0)

static SolarInputs standard_inputs(void) {
    SolarInputs inputs = {
        12,       /* panel_count */
        400.0,    /* panel_power_w */
        4.5,      /* peak_sun_hours */
        85.0,     /* performance_ratio_pct */
        15.0,     /* daily_household_demand_kwh */
        70.0,     /* self_consumption_pct */
        0.30,     /* electricity_price_eur_per_kwh */
        0.0,      /* export_tariff_eur_per_kwh */
        8000.0,   /* installation_cost_eur */
        0.0,      /* subsidy_eur */
        50.0,     /* annual_maintenance_eur */
        20,       /* analysis_years */
        0.5,      /* annual_degradation_pct */
        2.0       /* annual_electricity_price_increase_pct */
    };
    return inputs;
}

static void test_basic_energy_calculations(void) {
    SolarInputs inputs = standard_inputs();
    SolarResults results;
    char error[256];

    CHECK_NEAR("installed capacity is 4.8 kWp",
        calculate_installed_capacity_kwp(12, 400.0), 4.8, 0.000001);
    CHECK_NEAR("daily production is 18.36 kWh",
        calculate_daily_production_kwh(4.8, 4.5, 85.0), 18.36, 0.000001);

    CHECK_TRUE("standard input is accepted",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 1);
    CHECK_NEAR("annual production is 6701.4 kWh",
        results.annual_production_kwh, 6701.4, 0.0001);
    CHECK_NEAR("year-one solar use is 4690.98 kWh",
        results.year1_solar_used_kwh, 4690.98, 0.0001);
    CHECK_NEAR("year-one energy coverage is about 85.68 percent",
        results.year1_energy_coverage_pct, 85.68, 0.01);
}

static void test_edge_cases(void) {
    SolarInputs inputs = standard_inputs();
    SolarResults results;
    char error[256];

    inputs.peak_sun_hours = 0.0;
    CHECK_TRUE("zero sun hours are accepted",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 1);
    CHECK_NEAR("zero sun hours produce zero solar energy",
        results.annual_production_kwh, 0.0, 0.000001);

    inputs = standard_inputs();
    inputs.daily_household_demand_kwh = 0.0;
    CHECK_TRUE("zero household demand is handled safely",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 1);
    CHECK_NEAR("coverage is zero when household demand is zero",
        results.year1_energy_coverage_pct, 0.0, 0.000001);

    inputs = standard_inputs();
    inputs.self_consumption_pct = 100.0;
    CHECK_TRUE("100 percent self-consumption is accepted",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 1);
    CHECK_NEAR("solar use cannot exceed annual household demand",
        results.year1_solar_used_kwh, 5475.0, 0.0001);
}

static void test_validation(void) {
    SolarInputs inputs = standard_inputs();
    SolarResults results;
    char error[256];

    inputs.panel_count = -1;
    CHECK_TRUE("negative panel count is rejected",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 0);

    inputs = standard_inputs();
    inputs.performance_ratio_pct = 101.0;
    CHECK_TRUE("performance ratio above 100 percent is rejected",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 0);

    inputs = standard_inputs();
    inputs.subsidy_eur = 9000.0;
    CHECK_TRUE("subsidy greater than installation cost is rejected",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 0);
}

static void test_financial_projection(void) {
    SolarInputs inputs = standard_inputs();
    SolarResults results;
    char error[256];

    CHECK_TRUE("financial projection is calculated",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 1);
    CHECK_NEAR("first-year gross electricity savings are 1407.294 euros",
        results.year1_electricity_savings_eur, 1407.294, 0.001);
    CHECK_NEAR("first-year net benefit is 1357.294 euros",
        results.year1_net_benefit_eur, 1357.294, 0.001);
    CHECK_TRUE("investment payback is reached in the 20-year period",
        results.payback_reached == 1 && results.payback_years > 0.0);

    inputs.installation_cost_eur = 1000000.0;
    inputs.subsidy_eur = 0.0;
    CHECK_TRUE("investment without payback is reported correctly",
        calculate_solar_results(&inputs, &results, error, sizeof(error)) == 1
        && results.payback_reached == 0);
}

int main(void) {
    printf("Solar Energy Calculator - C unit tests\n\n");

    test_basic_energy_calculations();
    test_edge_cases();
    test_validation();
    test_financial_projection();

    printf("\nTest summary: %d passed, %d failed\n", tests_passed, tests_failed);
    return tests_failed == 0 ? 0 : 1;
}
