/*
 * Solar Energy Potential & Savings Analyzer
 *
 * Stage 1: a command-line C calculation engine.
 *
 * The program accepts 14 values as command-line arguments so that the same
 * executable can later be called by Docker, Kubernetes and the Python server.
 * It prints one JSON object, which will make the web integration easier.
 */

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static double minimum(double a, double b) {
    return (a < b) ? a : b;
}

static double maximum(double a, double b) {
    return (a > b) ? a : b;
}

static int set_error(char *error, size_t error_size, const char *message) {
    if (error != NULL && error_size > 0) {
        snprintf(error, error_size, "%s", message);
    }
    return 0;
}

#ifndef SOLAR_CALCULATOR_NO_MAIN
/* Parse a complete finite number. Inputs such as "12abc" are rejected. */
static int parse_double_argument(const char *text, double *value) {
    char *end = NULL;
    double parsed;

    errno = 0;
    parsed = strtod(text, &end);

    if (text == end || end == NULL || *end != '\0' || errno == ERANGE || !isfinite(parsed)) {
        return 0;
    }

    *value = parsed;
    return 1;
}

/* Parse a positive integer without silently accepting decimals. */
static int parse_positive_integer_argument(const char *text, int *value) {
    char *end = NULL;
    long parsed;

    errno = 0;
    parsed = strtol(text, &end, 10);

    if (text == end || end == NULL || *end != '\0' || errno == ERANGE || parsed <= 0 || parsed > 1000000) {
        return 0;
    }

    *value = (int)parsed;
    return 1;
}

#endif

int validate_solar_inputs(const SolarInputs *inputs, char *error, size_t error_size) {
    if (inputs == NULL) {
        return set_error(error, error_size, "Input data is missing.");
    }

    if (inputs->panel_count <= 0 || inputs->panel_count > 1000000) {
        return set_error(error, error_size, "Panel count must be a positive integer.");
    }
    if (!isfinite(inputs->panel_power_w) || inputs->panel_power_w <= 0.0 || inputs->panel_power_w > 5000.0) {
        return set_error(error, error_size, "Panel power must be greater than 0 and no more than 5000 watts.");
    }
    if (!isfinite(inputs->peak_sun_hours) || inputs->peak_sun_hours < 0.0 || inputs->peak_sun_hours > 24.0) {
        return set_error(error, error_size, "Peak sun hours must be between 0 and 24.");
    }
    if (!isfinite(inputs->performance_ratio_pct) || inputs->performance_ratio_pct < 0.0 || inputs->performance_ratio_pct > 100.0) {
        return set_error(error, error_size, "Performance ratio must be between 0 and 100 percent.");
    }
    if (!isfinite(inputs->daily_household_demand_kwh) || inputs->daily_household_demand_kwh < 0.0 || inputs->daily_household_demand_kwh > 100000.0) {
        return set_error(error, error_size, "Daily household demand must be between 0 and 100000 kWh.");
    }
    if (!isfinite(inputs->self_consumption_pct) || inputs->self_consumption_pct < 0.0 || inputs->self_consumption_pct > 100.0) {
        return set_error(error, error_size, "Self-consumption ratio must be between 0 and 100 percent.");
    }
    if (!isfinite(inputs->electricity_price_eur_per_kwh) || inputs->electricity_price_eur_per_kwh < 0.0 || inputs->electricity_price_eur_per_kwh > 1000.0) {
        return set_error(error, error_size, "Electricity price must be between 0 and 1000 euros per kWh.");
    }
    if (!isfinite(inputs->export_tariff_eur_per_kwh) || inputs->export_tariff_eur_per_kwh < 0.0 || inputs->export_tariff_eur_per_kwh > 1000.0) {
        return set_error(error, error_size, "Export tariff must be between 0 and 1000 euros per kWh.");
    }
    if (!isfinite(inputs->installation_cost_eur) || inputs->installation_cost_eur < 0.0 || inputs->installation_cost_eur > 1000000000.0) {
        return set_error(error, error_size, "Installation cost must be between 0 and 1000000000 euros.");
    }
    if (!isfinite(inputs->subsidy_eur) || inputs->subsidy_eur < 0.0 || inputs->subsidy_eur > inputs->installation_cost_eur) {
        return set_error(error, error_size, "Subsidy must be between zero and the installation cost.");
    }
    if (!isfinite(inputs->annual_maintenance_eur) || inputs->annual_maintenance_eur < 0.0 || inputs->annual_maintenance_eur > 1000000000.0) {
        return set_error(error, error_size, "Annual maintenance cost must be between 0 and 1000000000 euros.");
    }
    if (inputs->analysis_years <= 0 || inputs->analysis_years > 50) {
        return set_error(error, error_size, "Analysis period must be between 1 and 50 years.");
    }
    if (!isfinite(inputs->annual_degradation_pct) || inputs->annual_degradation_pct < 0.0 || inputs->annual_degradation_pct > 100.0) {
        return set_error(error, error_size, "Annual degradation must be between 0 and 100 percent.");
    }
    if (!isfinite(inputs->annual_electricity_price_increase_pct) || inputs->annual_electricity_price_increase_pct < 0.0 || inputs->annual_electricity_price_increase_pct > 100.0) {
        return set_error(error, error_size, "Annual electricity price increase must be between 0 and 100 percent.");
    }

    if (error != NULL && error_size > 0) {
        error[0] = '\0';
    }
    return 1;
}

double calculate_installed_capacity_kwp(int panel_count, double panel_power_w) {
    return ((double)panel_count * panel_power_w) / 1000.0;
}

double calculate_daily_production_kwh(double capacity_kwp, double peak_sun_hours, double performance_ratio_pct) {
    return capacity_kwp * peak_sun_hours * (performance_ratio_pct / 100.0);
}

/*
 * Calculate first-year energy results and the long-term financial projection.
 * Returns 1 on success and 0 if the supplied inputs are invalid.
 */
int calculate_solar_results(const SolarInputs *inputs, SolarResults *results, char *error, size_t error_size) {
    double self_consumption_ratio;
    double degradation_ratio;
    double price_increase_ratio;
    double cumulative_cash_flow;
    int year;

    if (results == NULL) {
        return set_error(error, error_size, "Output data is missing.");
    }
    if (!validate_solar_inputs(inputs, error, error_size)) {
        return 0;
    }

    memset(results, 0, sizeof(*results));

    self_consumption_ratio = inputs->self_consumption_pct / 100.0;
    degradation_ratio = inputs->annual_degradation_pct / 100.0;
    price_increase_ratio = inputs->annual_electricity_price_increase_pct / 100.0;

    results->installed_capacity_kwp = calculate_installed_capacity_kwp(
        inputs->panel_count, inputs->panel_power_w);
    results->daily_production_kwh = calculate_daily_production_kwh(
        results->installed_capacity_kwp,
        inputs->peak_sun_hours,
        inputs->performance_ratio_pct);
    results->annual_production_kwh = results->daily_production_kwh * DAYS_PER_YEAR;
    results->annual_household_demand_kwh = inputs->daily_household_demand_kwh * DAYS_PER_YEAR;

    /* First-year energy balance. Direct solar use cannot exceed household demand. */
    results->year1_solar_used_kwh = minimum(
        results->annual_production_kwh * self_consumption_ratio,
        results->annual_household_demand_kwh);
    results->year1_surplus_kwh = maximum(
        results->annual_production_kwh - results->year1_solar_used_kwh, 0.0);
    results->year1_grid_import_kwh = maximum(
        results->annual_household_demand_kwh - results->year1_solar_used_kwh, 0.0);

    if (results->annual_household_demand_kwh > 0.0) {
        results->year1_energy_coverage_pct =
            (results->year1_solar_used_kwh / results->annual_household_demand_kwh) * 100.0;
    } else {
        /* No household demand means coverage is defined as zero, not undefined. */
        results->year1_energy_coverage_pct = 0.0;
    }

    results->year1_electricity_savings_eur =
        results->year1_solar_used_kwh * inputs->electricity_price_eur_per_kwh;
    results->year1_export_revenue_eur =
        results->year1_surplus_kwh * inputs->export_tariff_eur_per_kwh;
    results->year1_maintenance_cost_eur = inputs->annual_maintenance_eur;
    results->year1_net_benefit_eur = results->year1_electricity_savings_eur
        + results->year1_export_revenue_eur
        - results->year1_maintenance_cost_eur;

    results->initial_net_investment_eur = inputs->installation_cost_eur - inputs->subsidy_eur;
    results->payback_reached = 0;
    results->payback_years = -1.0; /* -1 means that payback was not reached. */

    if (results->initial_net_investment_eur == 0.0) {
        results->payback_reached = 1;
        results->payback_years = 0.0;
    }

    cumulative_cash_flow = -results->initial_net_investment_eur;

    for (year = 1; year <= inputs->analysis_years; year++) {
        double year_factor = pow(1.0 - degradation_ratio, (double)(year - 1));
        double production = results->annual_production_kwh * year_factor;
        double household_demand = results->annual_household_demand_kwh;
        double solar_used = minimum(production * self_consumption_ratio, household_demand);
        double surplus = maximum(production - solar_used, 0.0);
        double electricity_price = inputs->electricity_price_eur_per_kwh
            * pow(1.0 + price_increase_ratio, (double)(year - 1));
        double electricity_savings = solar_used * electricity_price;
        double export_revenue = surplus * inputs->export_tariff_eur_per_kwh;
        double annual_net_benefit = electricity_savings + export_revenue
            - inputs->annual_maintenance_eur;
        double previous_cash_flow = cumulative_cash_flow;

        cumulative_cash_flow += annual_net_benefit;

        /* Estimate the crossing point within the year using linear interpolation. */
        if (!results->payback_reached && previous_cash_flow < 0.0
            && cumulative_cash_flow >= 0.0 && annual_net_benefit > 0.0) {
            results->payback_reached = 1;
            results->payback_years = (double)(year - 1)
                + (-previous_cash_flow / annual_net_benefit);
        }
    }

    results->cumulative_net_result_eur = cumulative_cash_flow;
    return 1;
}

#ifndef SOLAR_CALCULATOR_NO_MAIN
static void print_json_results(const SolarInputs *inputs, const SolarResults *results) {
    printf("{\n");
    printf("  \"ok\": true,\n");
    printf("  \"installed_capacity_kwp\": %.6f,\n", results->installed_capacity_kwp);
    printf("  \"daily_production_kwh\": %.6f,\n", results->daily_production_kwh);
    printf("  \"annual_production_kwh\": %.6f,\n", results->annual_production_kwh);
    printf("  \"annual_household_demand_kwh\": %.6f,\n", results->annual_household_demand_kwh);
    printf("  \"year1_solar_used_kwh\": %.6f,\n", results->year1_solar_used_kwh);
    printf("  \"year1_surplus_kwh\": %.6f,\n", results->year1_surplus_kwh);
    printf("  \"year1_grid_import_kwh\": %.6f,\n", results->year1_grid_import_kwh);
    printf("  \"year1_energy_coverage_pct\": %.6f,\n", results->year1_energy_coverage_pct);
    printf("  \"year1_electricity_savings_eur\": %.6f,\n", results->year1_electricity_savings_eur);
    printf("  \"year1_export_revenue_eur\": %.6f,\n", results->year1_export_revenue_eur);
    printf("  \"year1_maintenance_cost_eur\": %.6f,\n", results->year1_maintenance_cost_eur);
    printf("  \"year1_net_benefit_eur\": %.6f,\n", results->year1_net_benefit_eur);
    printf("  \"initial_net_investment_eur\": %.6f,\n", results->initial_net_investment_eur);
    printf("  \"payback_reached\": %s,\n", results->payback_reached ? "true" : "false");
    if (results->payback_reached) {
        printf("  \"payback_years\": %.6f,\n", results->payback_years);
    } else {
        printf("  \"payback_years\": null,\n");
    }
    printf("  \"analysis_period_years\": %d,\n", inputs->analysis_years);
   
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

    if (!parse_positive_integer_argument(argv[1], &inputs.panel_count)
        || !parse_double_argument(argv[2], &inputs.panel_power_w)
        || !parse_double_argument(argv[3], &inputs.peak_sun_hours)
        || !parse_double_argument(argv[4], &inputs.performance_ratio_pct)
        || !parse_double_argument(argv[5], &inputs.daily_household_demand_kwh)
        || !parse_double_argument(argv[6], &inputs.self_consumption_pct)
        || !parse_double_argument(argv[7], &inputs.electricity_price_eur_per_kwh)
        || !parse_double_argument(argv[8], &inputs.export_tariff_eur_per_kwh)
        || !parse_double_argument(argv[9], &inputs.installation_cost_eur)
        || !parse_double_argument(argv[10], &inputs.subsidy_eur)
        || !parse_double_argument(argv[11], &inputs.annual_maintenance_eur)
        || !parse_positive_integer_argument(argv[12], &inputs.analysis_years)
        || !parse_double_argument(argv[13], &inputs.annual_degradation_pct)
        || !parse_double_argument(argv[14], &inputs.annual_electricity_price_increase_pct)) {
        fprintf(stderr, "Error: one or more arguments are not valid numbers or integers.\n");
        return 1;
    }

    if (!calculate_solar_results(&inputs, &results, error, sizeof(error))) {
        fprintf(stderr, "Error: %s\n", error);
        return 2;
    }

    print_json_results(&inputs, &results);
    return 0;
}
#endif
