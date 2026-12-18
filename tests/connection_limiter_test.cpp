#include "connection_limiter.hpp"

#include <gtest/gtest.h>

namespace streamer {
namespace {

TEST(ConnectionLimiterTest, AcquiresUpToTheLimitThenRefuses) {
    ConnectionLimiter limiter(2);

    EXPECT_TRUE(limiter.tryAcquire());
    EXPECT_TRUE(limiter.tryAcquire());
    EXPECT_FALSE(limiter.tryAcquire());
}

TEST(ConnectionLimiterTest, ReleasingFreesUpASlotForTheNextAcquire) {
    ConnectionLimiter limiter(1);

    ASSERT_TRUE(limiter.tryAcquire());
    EXPECT_FALSE(limiter.tryAcquire());

    limiter.release();
    EXPECT_TRUE(limiter.tryAcquire());
}

TEST(ConnectionLimiterTest, ActiveCountTracksAcquireAndRelease) {
    ConnectionLimiter limiter(3);
    EXPECT_EQ(limiter.activeCount(), 0U);

    ASSERT_TRUE(limiter.tryAcquire());
    ASSERT_TRUE(limiter.tryAcquire());
    EXPECT_EQ(limiter.activeCount(), 2U);

    limiter.release();
    EXPECT_EQ(limiter.activeCount(), 1U);
}

TEST(ConnectionLimiterTest, ConnectionSlotReleasesTheAcquiredSlotWhenItGoesOutOfScope) {
    ConnectionLimiter limiter(1);
    ASSERT_TRUE(limiter.tryAcquire()); // the slot ConnectionSlot below is guarding

    {
        ConnectionSlot slot(limiter);
        (void)slot;
        EXPECT_FALSE(limiter.tryAcquire()) << "at capacity while the guarded slot is still held";
    }

    EXPECT_TRUE(limiter.tryAcquire()) << "the slot's destructor should have released it on scope exit";
}

} // namespace
} // namespace streamer
