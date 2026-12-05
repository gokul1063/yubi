#include "elasticity.h"

#include <cmath>
#include <limits>

namespace bond {

const char* revenue_behavior_name(RevenueBehavior b) {
    switch (b) {
        case RevenueBehavior::UNBOUNDED_AS_PRICE_TO_ZERO: return "UNBOUNDED_AS_PRICE_TO_ZERO";
        case RevenueBehavior::UNBOUNDED_AS_PRICE_TO_INFINITY: return "UNBOUNDED_AS_PRICE_TO_INFINITY";
        case RevenueBehavior::CONSTANT_REVENUE: return "CONSTANT_REVENUE";
    }
    return "UNKNOWN";
}

ElasticityResult analyze_constant_elasticity(double a, double e, double price) {
    ElasticityResult result;
    result.elasticity = -e;
    result.quantity = a * std::pow(price, -e);
    result.revenue = price * result.quantity;
    result.has_finite_maximum = false;
    result.revenue_maximizing_price = std::numeric_limits<double>::quiet_NaN();

    if (e > 1.0) {
        result.behavior = RevenueBehavior::UNBOUNDED_AS_PRICE_TO_ZERO;
    } else if (e < 1.0) {
        result.behavior = RevenueBehavior::UNBOUNDED_AS_PRICE_TO_INFINITY;
    } else {
        result.behavior = RevenueBehavior::CONSTANT_REVENUE;
    }
    return result;
}

FitResult fit_log_log(const std::vector<double>& prices, const std::vector<double>& quantities) {
    FitResult result;
    if (prices.size() != quantities.size() || prices.size() < 2) {
        result.message = "need at least two (price, quantity) pairs";
        return result;
    }

    const double n = static_cast<double>(prices.size());
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    for (size_t i = 0; i < prices.size(); ++i) {
        if (!(prices[i] > 0.0) || !(quantities[i] > 0.0)) {
            result.message = "prices and quantities must be positive";
            return result;
        }
        const double x = std::log(prices[i]);
        const double y = std::log(quantities[i]);
        sx += x;
        sy += y;
        sxx += x * x;
        sxy += x * y;
    }
    const double denominator = n * sxx - sx * sx;
    if (std::fabs(denominator) < 1e-15) {
        result.message = "prices must not all be identical";
        return result;
    }
    const double slope = (n * sxy - sx * sy) / denominator;
    const double intercept = (sy - slope * sx) / n;

    result.ok = true;
    result.e = -slope;
    result.a = std::exp(intercept);
    return result;
}

double yield_elasticity_of_price(double modified_duration, double yield) {
    return -modified_duration * yield;
}

}  // namespace bond
