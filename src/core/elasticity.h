#pragma once

#include <string>
#include <vector>

namespace bond {

// Interpretation of the challenge's ambiguous "elasticity" requirement:
// constant-elasticity demand Q = a * P^(-e), with e > 0. Under this model the
// point elasticity is -e everywhere. Revenue R = P*Q = a*P^(1-e), so it has no
// finite interior maximum: it is unbounded as P -> 0 when e > 1, unbounded as
// P -> infinity when e < 1, and constant when e == 1. We report that behaviour
// explicitly instead of returning a meaningless price.
enum class RevenueBehavior {
    UNBOUNDED_AS_PRICE_TO_ZERO,      // e > 1: lower price always raises revenue
    UNBOUNDED_AS_PRICE_TO_INFINITY,  // e < 1: higher price always raises revenue
    CONSTANT_REVENUE,                // e == 1: revenue is a at every price
};

const char* revenue_behavior_name(RevenueBehavior b);

struct ElasticityResult {
    double elasticity = 0.0;  // -e
    double quantity = 0.0;
    double revenue = 0.0;
    bool has_finite_maximum = false;
    double revenue_maximizing_price = 0.0;  // only meaningful if has_finite_maximum
    RevenueBehavior behavior = RevenueBehavior::CONSTANT_REVENUE;
};

ElasticityResult analyze_constant_elasticity(double a, double e, double price);

struct FitResult {
    bool ok = false;
    std::string message;
    double a = 0.0;
    double e = 0.0;
};

// Ordinary least squares on ln(Q) = ln(a) - e*ln(P). Requires at least two
// strictly positive (price, quantity) pairs with distinct prices.
FitResult fit_log_log(const std::vector<double>& prices, const std::vector<double>& quantities);

// Yield elasticity of the bond price: dP/dy * y/P = -modified_duration * y.
double yield_elasticity_of_price(double modified_duration, double yield);

}  // namespace bond
