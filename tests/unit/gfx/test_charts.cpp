#include <doctest/doctest.h>

#include "core/gfx/charts.h"

TEST_CASE("chart data counts its points and adds their values") {
    ChartData data;
    CHECK(data.count() == 0);
    CHECK(data.totalValue() == 0.0);

    data.addDataPoint("A", 10.0);
    data.addDataPoint("B", 15.5);
    CHECK(data.count() == 2);
    CHECK(data.totalValue() == doctest::Approx(25.5));

    data.clear();
    CHECK(data.count() == 0);
}
