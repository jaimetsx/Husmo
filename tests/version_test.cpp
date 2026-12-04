#include "husmo/version.hpp"

#include <gtest/gtest.h>

TEST(Version, MatchesProjectVersion) {
    EXPECT_EQ(husmo::version(), "0.1.0");
}
