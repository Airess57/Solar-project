#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define DAYS_PER_YEAR 365.0
#define REQUIRED_ARGUMENTS 14

typedef struct {
    int panel_count;
    double panel_power_w;
    double peak_sun_hours;
    double performance_ratio_pct;
    double daily_household_demand_kwh;
    double self_consumption_pct;
    double electricity_price_eur_per_kwh;
    double export_tariff_eur_per_kwh;
    double installation_cost_eur;
    double subsidy_eur;
    double annual_maintenance_eur;
    int analysis_years;
    double annual_degradation_pct;
    double annual_electricity_price_increase_pct;
} SolarInputs;

typedef struct {
    double installed_capacity_kwp;
    double daily_production_kwh;
    double annual_production_kwh;
    double annual_household_demand_kwh;
    double year1_solar_used_kwh;
    double year1_surplus_kwh;
    double year1_grid_import_kwh;
    double year1_energy_coverage_pct;
    double year1_electricity_savings_eur;
    double year1_export_revenue_eur;
    double year1_maintenance_cost_eur;
    double year1_net_benefit_eur;
    double initial_net_investment_eur;
    int payback_reached;
    double payback_years;
    double cumulative_net_result_eur;
} SolarResults;

static int in_range(double value, double low, double high) {
    return value >= low && value <= high;
}

static int set_error(char *error, size_t error_size, const char *message) {
    if (error != NULL && error_size > 0) {
        snprintf(error, error_size, "%s", message);
    }
    return 0;
}

#ifndef SOLAR_CALCULATOR_NO_MAIN
static int parse_double_argument(const char *text, double *value) {
    char *end = NULL;
    double parsed;

    errno = 0;
    parsed = strtod(text, &end);

    if (text == end || *end != '\0' ||
        errno == ERANGE || !isfinite(parsed)) {
        return 0;
    }

    *value = parsed;
    return 1;
}
#endif

int validate_solar_inputs(const SolarInputs *inputs, char *error,
                          size_t error_size) {
    if (inputs == NULL) {
        return set_error(error, error_size, "Input data is missing.");
    }

    if (inputs->panel_count <= 0 || inputs->panel_count > 1000000) {
        return set_error(error, error_size,
            "Panel count must be a positive integer.");
    }

    if (!in_range(inputs->panel_power_w, 0.0, 5000.0) ||
        inputs->panel_power_w == 0.0) {
        return set_error(error, error_size,
            "Panel power must be greater than 0 and no more than 5000 watts.");
    }

    if (!in_range(inputs->peak_sun_hours, 0.0, 24.0)) {
        return set_error(error, error_size,
            "Peak sun hours must be between 0 and 24.");
    }

    if (!in_range(inputs->performance_ratio_pct, 0.0, 100.0)) {
        return set_error(error, error_size,
            "Performance ratio must be between 0 and 100 percent.");
    }

    if (!in_range(inputs->daily_household_demand_kwh, 0.0, 100000.0)) {
        return set_error(error, error_size,
            "Daily household demand must be between 0 and 100000 kWh.");
    }

    if (!in_range(inputs->self_consumption_pct, 0.0, 100.0)) {
        return set_error(error, error_size,
            "Self-consumption ratio must be between 0 and 100 percent.");
    }

    if (!in_range(inputs->electricity_price_eur_per_kwh, 0.0, 1000.0)) {
        return set_error(error, error_size,
            "Electricity price must be between 0 and 1000 euros per kWh.");
    }

    if (!in_range(inputs->export_tariff_eur_per_kwh, 0.0, 1000.0)) {
        return set_error(error, error_size,
            "Export tariff must be between 0 and 1000 euros per kWh.");
    }

    if (!in_range(inputs->installation_cost_eur, 0.0, 1000000000.0)) {
        return set_error(error, error_size,
            "Installation cost must be between 0 and 1000000000 euros.");
    }

    if (!in_range(inputs->subsidy_eur, 0.0, inputs->installation_cost_eur)) {
        return set_error(error, error_size,
            "Subsidy must be between zero and the installation cost.");
    }

    if (!in_range(inputs->annual_maintenance_eur, 0.0, 1000000000.0)) {
        return set_error(error, error_size,
            "Annual maintenance cost must be between 0 and 1000000000 euros.");
    }

    if (inputs->analysis_years <= 0 || inputs->analysis_years > 50) {
        return set_error(error, error_size,
            "Analysis period must be between 1 and 50 years.");
    }

    if (!in_range(inputs->annual_degradation_pct, 0.0, 100.0)) {
        return set_error(error, error_size,
            "Annual degradation must be between 0 and 100 percent.");
    }

    if (!in_range(inputs->annual_electricity_price_increase_pct, 0.0, 100.0)) {
        return set_error(error, error_size,
            "Annual electricity price increase must be between 0 and 100 percent.");
    }

    if (error != NULL && error_size > 0) {
        error[0] = '\0';
    }

    return 1;
}

double calculate_installed_capacity_kwp(int panel_count, double panel_power_w) {
    return (panel_count * panel_power_w) / 1000.0;
}

double calculate_daily_production_kwh(double capacity_kwp,
                                     double peak_sun_hours,
                                     double performance_ratio_pct) {
    return capacity_kwp * peak_sun_hours * (performance_ratio_pct / 100.0);
}

int calculate_solar_results(const SolarInputs *inputs, SolarResults *results,
                            char *error, size_t error_size) {
    if (results == NULL) {
        return set_error(error, error_size, "Output data is missing.");
    }

    if (!validate_solar_inputs(inputs, error, error_size)) {
        return 0;
    }

    results->installed_capacity_kwp = calculate_installed_capacity_kwp(
        inputs->panel_count, inputs->panel_power_w);

    results->daily_production_kwh = calculate_daily_production_kwh(
        results->installed_capacity_kwp,
        inputs->peak_sun_hours,
        inputs->performance_ratio_pct);

    results->annual_production_kwh =
        results->daily_production_kwh * DAYS_PER_YEAR;

    results->annual_household_demand_kwh =
        inputs->daily_household_demand_kwh * DAYS_PER_YEAR;

    double production = results->annual_production_kwh;
    double demand = results->annual_household_demand_kwh;
    double price = inputs->electricity_price_eur_per_kwh;

    double self_consumption = inputs->self_consumption_pct / 100.0;
    double degradation = inputs->annual_degradation_pct / 100.0;
    double price_increase = inputs->annual_electricity_price_increase_pct / 100.0;

    results->initial_net_investment_eur =
        inputs->installation_cost_eur - inputs->subsidy_eur;

    double balance = -results->initial_net_investment_eur;

    results->payback_reached = 0;
    results->payback_years = -1.0;

    if (balance == 0.0) {
        results->payback_reached = 1;
        results->payback_years = 0.0;
    }

    for (int year = 1; year <= inputs->analysis_years; year++) {
        double used = production * self_consumption;

        if (used > demand) {
            used = demand;
        }

        double surplus = production - used;
        double savings = used * price;
        double revenue = surplus * inputs->export_tariff_eur_per_kwh;
        double benefit = savings + revenue - inputs->annual_maintenance_eur;

        // Save the first year's results for the website.
        if (year == 1) {
            results->year1_solar_used_kwh = used;
            results->year1_surplus_kwh = surplus;
            results->year1_grid_import_kwh = demand - used;
            results->year1_energy_coverage_pct = 0.0;

            if (demand > 0) {
                results->year1_energy_coverage_pct = used / demand * 100.0;
            }

            results->year1_electricity_savings_eur = savings;
            results->year1_export_revenue_eur = revenue;
            results->year1_maintenance_cost_eur = inputs->annual_maintenance_eur;
            results->year1_net_benefit_eur = benefit;
        }

        double old_balance = balance;
        balance += benefit;

        if (!results->payback_reached && old_balance < 0 &&
            balance >= 0 && benefit > 0) {

            results->payback_reached = 1;
            results->payback_years = year - 1 + (-old_balance / benefit);
        }

        // Update production and electricity price for the next year.
        production = production * (1.0 - degradation);
        price = price * (1.0 + price_increase);
    }

    results->cumulative_net_result_eur = balance;

    return 1;
}

#ifndef SOLAR_CALCULATOR_NO_MAIN

static void print_json_results(const SolarInputs *inputs,
                               const SolarResults *results) {
    printf("{\n");
    printf("  \"ok\": true,\n");

    printf("  \"installed_capacity_kwp\": %.6f,\n",
        results->installed_capacity_kwp);

    printf("  \"daily_production_kwh\": %.6f,\n",
        results->daily_production_kwh);

    printf("  \"annual_production_kwh\": %.6f,\n",
        results->annual_production_kwh);

    printf("  \"annual_household_demand_kwh\": %.6f,\n",
        results->annual_household_demand_kwh);

    printf("  \"year1_solar_used_kwh\": %.6f,\n",
        results->year1_solar_used_kwh);

    printf("  \"year1_surplus_kwh\": %.6f,\n",
        results->year1_surplus_kwh);

    printf("  \"year1_grid_import_kwh\": %.6f,\n",
        results->year1_grid_import_kwh);

    printf("  \"year1_energy_coverage_pct\": %.6f,\n",
        results->year1_energy_coverage_pct);

    printf("  \"year1_electricity_savings_eur\": %.6f,\n",
        results->year1_electricity_savings_eur);

    printf("  \"year1_export_revenue_eur\": %.6f,\n",
        results->year1_export_revenue_eur);

    printf("  \"year1_maintenance_cost_eur\": %.6f,\n",
        results->year1_maintenance_cost_eur);

    printf("  \"year1_net_benefit_eur\": %.6f,\n",
        results->year1_net_benefit_eur);

    printf("  \"initial_net_investment_eur\": %.6f,\n",
        results->initial_net_investment_eur);

    printf("  \"payback_reached\": %s,\n",
        results->payback_reached ? "true" : "false");

    if (results->payback_reached) {
        printf("  \"payback_years\": %.6f,\n", results->payback_years);
    } else {
        printf("  \"payback_years\": null,\n");
    }

    printf("  \"analysis_period_years\": %d,\n",
        inputs->analysis_years);

    printf("  \"cumulative_net_result_eur\": %.6f,\n",
        results->cumulative_net_result_eur);

    const char *financial_status;
    const char *financial_warning;

    if (results->cumulative_net_result_eur < 0.0) {
        financial_status = "loss";
        financial_warning =
            "This investment is projected to result in a financial loss.";
    } else if (!results->payback_reached) {
        financial_status = "no_payback";
        financial_warning =
            "The investment is not expected to pay back within the selected period.";
    } else {
        financial_status = "positive";
        financial_warning =
            "The investment is projected to recover its initial cost within the selected period.";
    }

    printf("  \"financial_status\": \"%s\",\n", financial_status);
    printf("  \"financial_warning\": \"%s\"\n", financial_warning);

    printf("}\n");
}

int main(int argc, char *argv[]) {
    SolarInputs inputs;
    SolarResults results;
    char error[256];

    if (argc != REQUIRED_ARGUMENTS + 1) {
        fprintf(stderr,
            "Usage: %s <panels> <panel_watts> <sun_hours> <performance_pct> "
            "<daily_demand_kwh> <self_consumption_pct> <electricity_price> "
            "<export_tariff> <installation_cost> <subsidy> <annual_maintenance> "
            "<analysis_years> <annual_degradation_pct> <annual_price_increase_pct>\n",
            argv[0]);

        return 1;
    }

    double values[REQUIRED_ARGUMENTS];

    for (int i = 0; i < REQUIRED_ARGUMENTS; i++) {
        if (!parse_double_argument(argv[i + 1], &values[i])) {
            fprintf(stderr,
                "Error: one or more arguments are not valid numbers or integers.\n");

            return 1;
        }
    }

    // Panel count and analysis years must be whole numbers.
    if (values[0] < 1 || values[0] > 1000000 ||
        values[11] < 1 || values[11] > 1000000 ||
        values[0] != (int)values[0] ||
        values[11] != (int)values[11]) {

        fprintf(stderr,
            "Error: one or more arguments are not valid numbers or integers.\n");

        return 1;
    }

    inputs.panel_count = (int)values[0];
    inputs.panel_power_w = values[1];
    inputs.peak_sun_hours = values[2];
    inputs.performance_ratio_pct = values[3];
    inputs.daily_household_demand_kwh = values[4];
    inputs.self_consumption_pct = values[5];
    inputs.electricity_price_eur_per_kwh = values[6];
    inputs.export_tariff_eur_per_kwh = values[7];
    inputs.installation_cost_eur = values[8];
    inputs.subsidy_eur = values[9];
    inputs.annual_maintenance_eur = values[10];
    inputs.analysis_years = (int)values[11];
    inputs.annual_degradation_pct = values[12];
    inputs.annual_electricity_price_increase_pct = values[13];

    if (!calculate_solar_results(&inputs, &results, error, sizeof(error))) {
        fprintf(stderr, "Error: %s\n", error);
        return 2;
    }

    print_json_results(&inputs, &results);

    return 0;
}

#endif