#include <cstdint>
#include <AFH.h>
#include <unity.h>

// Use a local instance for testing (not the global AFH)
static AdaptiveFreqHopping afh;

void setUp()
{
    afh.init(20, 10); // 20 channels, sync channel = 10
}

void tearDown() {}

void test_afh_init_no_blacklisted()
{
    // After init, no channels should be blacklisted
    TEST_ASSERT_FALSE(afh.isActive());
    TEST_ASSERT_EQUAL(20, afh.getActiveChannelCount());
    for (uint8_t i = 0; i < 20; i++)
    {
        TEST_ASSERT_FALSE(afh.isBlacklisted(i));
    }
}

void test_afh_effective_channel_passthrough()
{
    // With no blacklist, getEffectiveChannel returns the input unchanged
    for (uint8_t i = 0; i < 20; i++)
    {
        TEST_ASSERT_EQUAL(i, afh.getEffectiveChannel(i));
    }
}

void test_afh_blacklist_bad_channels()
{
    // Simulate channel 5 being consistently bad (0% success)
    for (int i = 0; i < 20; i++)
    {
        afh.recordFailure(5);
    }
    // Other channels are fine
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 5)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }

    afh.evaluate();

    TEST_ASSERT_TRUE(afh.isBlacklisted(5));
    TEST_ASSERT_TRUE(afh.isActive());
    TEST_ASSERT_EQUAL(19, afh.getActiveChannelCount());
}

void test_afh_skip_blacklisted_channel()
{
    // Blacklist channel 5 via recording failures
    for (int i = 0; i < 20; i++)
    {
        afh.recordFailure(5);
    }
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 5)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }
    afh.evaluate();

    // Channel 5 should map to the next non-blacklisted channel (6)
    TEST_ASSERT_EQUAL(6, afh.getEffectiveChannel(5));

    // Other channels remain unchanged
    TEST_ASSERT_EQUAL(0, afh.getEffectiveChannel(0));
    TEST_ASSERT_EQUAL(4, afh.getEffectiveChannel(4));
    TEST_ASSERT_EQUAL(6, afh.getEffectiveChannel(6));
    TEST_ASSERT_EQUAL(19, afh.getEffectiveChannel(19));
}

void test_afh_sync_channel_never_blacklisted()
{
    // Sync channel is 10. Try to make it fail everything.
    for (int i = 0; i < 20; i++)
    {
        afh.recordFailure(10);
    }
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 10)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }
    afh.evaluate();

    // Sync channel must never be blacklisted
    TEST_ASSERT_FALSE(afh.isBlacklisted(10));
    TEST_ASSERT_EQUAL(10, afh.getEffectiveChannel(10));
}

void test_afh_min_active_channels()
{
    // With 20 channels and 25% min, at least 5 must remain active.
    // Try to blacklist 18 channels (all except sync + one other).
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch == 10) continue; // sync
        for (int i = 0; i < 20; i++)
        {
            afh.recordFailure(ch);
        }
    }
    // Only sync channel gets success
    for (int i = 0; i < 20; i++)
    {
        afh.recordSuccess(10);
    }
    afh.evaluate();

    // minActive = 20 * 25 / 100 = 5
    // So at most 15 channels can be blacklisted
    TEST_ASSERT_GREATER_OR_EQUAL(5, afh.getActiveChannelCount());
    TEST_ASSERT_FALSE(afh.isBlacklisted(10)); // sync never blacklisted
}

void test_afh_reset_clears_blacklist()
{
    // Blacklist some channels
    for (int i = 0; i < 20; i++)
    {
        afh.recordFailure(3);
    }
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 3)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }
    afh.evaluate();
    TEST_ASSERT_TRUE(afh.isBlacklisted(3));

    // Reset should clear everything
    afh.reset();
    TEST_ASSERT_FALSE(afh.isBlacklisted(3));
    TEST_ASSERT_FALSE(afh.isActive());
    TEST_ASSERT_EQUAL(20, afh.getActiveChannelCount());
}

void test_afh_channels_below_threshold_not_blacklisted()
{
    // Channel with 60% success rate (above 50% threshold) should NOT be blacklisted
    for (int i = 0; i < 12; i++)
    {
        afh.recordSuccess(7);
    }
    for (int i = 0; i < 8; i++)
    {
        afh.recordFailure(7);
    }
    afh.evaluate();

    TEST_ASSERT_FALSE(afh.isBlacklisted(7));
}

void test_afh_channels_at_threshold_blacklisted()
{
    // Channel with exactly 40% success rate (below 50% threshold) should be blacklisted
    for (int i = 0; i < 8; i++)
    {
        afh.recordSuccess(7);
    }
    for (int i = 0; i < 12; i++)
    {
        afh.recordFailure(7);
    }
    // Other channels fine
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 7)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }
    afh.evaluate();

    TEST_ASSERT_TRUE(afh.isBlacklisted(7));
}

void test_afh_set_blacklist_bitmap()
{
    // Simulate TX receiving a blacklist bitmap from RX
    uint8_t bitmap[3] = {0}; // 20 channels needs 3 bytes
    bitmap[0] = 0x22; // blacklist channels 1 and 5 (bits 1 and 5)

    afh.setBlacklistBitmap(bitmap, sizeof(bitmap));

    TEST_ASSERT_TRUE(afh.isBlacklisted(1));
    TEST_ASSERT_TRUE(afh.isBlacklisted(5));
    TEST_ASSERT_FALSE(afh.isBlacklisted(0));
    TEST_ASSERT_FALSE(afh.isBlacklisted(2));
    TEST_ASSERT_EQUAL(18, afh.getActiveChannelCount());
}

void test_afh_set_blacklist_bitmap_protects_sync()
{
    // Even if the bitmap tries to blacklist the sync channel (10), it should be cleared
    uint8_t bitmap[3] = {0};
    bitmap[1] = 0x04; // bit 2 of byte 1 = channel 10

    afh.setBlacklistBitmap(bitmap, sizeof(bitmap));

    TEST_ASSERT_FALSE(afh.isBlacklisted(10));
}

void test_afh_skip_wraps_around()
{
    // Blacklist channel 19 (last channel). Skip should wrap to channel 0.
    uint8_t bitmap[3] = {0};
    bitmap[2] = 0x08; // bit 3 of byte 2 = channel 19

    afh.setBlacklistBitmap(bitmap, sizeof(bitmap));

    TEST_ASSERT_EQUAL(0, afh.getEffectiveChannel(19));
}

void test_afh_skip_consecutive_blacklisted()
{
    // Blacklist channels 3, 4, 5 consecutively
    uint8_t bitmap[3] = {0};
    bitmap[0] = 0x38; // bits 3,4,5

    afh.setBlacklistBitmap(bitmap, sizeof(bitmap));

    // Channel 3 should skip to 6 (next clean)
    TEST_ASSERT_EQUAL(6, afh.getEffectiveChannel(3));
    // Channel 4 should also skip to 6
    TEST_ASSERT_EQUAL(6, afh.getEffectiveChannel(4));
    // Channel 5 should also skip to 6
    TEST_ASSERT_EQUAL(6, afh.getEffectiveChannel(5));
    // Channel 6 should stay at 6
    TEST_ASSERT_EQUAL(6, afh.getEffectiveChannel(6));
}

void test_afh_insufficient_samples_not_blacklisted()
{
    // Channel with only 5 samples (below AFH_MIN_SAMPLES=10) should not be blacklisted
    // even if all are failures
    for (int i = 0; i < 5; i++)
    {
        afh.recordFailure(7);
    }
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 7)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }
    afh.evaluate();

    TEST_ASSERT_FALSE(afh.isBlacklisted(7));
}

void test_afh_evaluate_resets_counters()
{
    // After evaluate, a previously-bad channel should recover if it becomes good
    // First: blacklist channel 3
    for (int i = 0; i < 20; i++)
    {
        afh.recordFailure(3);
    }
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 3)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }
    afh.evaluate();
    TEST_ASSERT_TRUE(afh.isBlacklisted(3));

    // Now channel 3 recovers (100% success in next window)
    for (int i = 0; i < 20; i++)
    {
        afh.recordSuccess(3);
    }
    for (uint8_t ch = 0; ch < 20; ch++)
    {
        if (ch != 3)
        {
            for (int i = 0; i < 20; i++)
            {
                afh.recordSuccess(ch);
            }
        }
    }
    afh.evaluate();
    TEST_ASSERT_FALSE(afh.isBlacklisted(3));
}

void test_afh_bitmap_size()
{
    TEST_ASSERT_EQUAL(3, afh.getBlacklistBitmapSize()); // ceil(20/8) = 3

    // Test with 80 channels
    AdaptiveFreqHopping afh80;
    afh80.init(80, 40);
    TEST_ASSERT_EQUAL(10, afh80.getBlacklistBitmapSize()); // ceil(80/8) = 10
}

void test_afh_out_of_range_channel()
{
    // Channels beyond numChannels should not be blacklisted and pass through
    TEST_ASSERT_FALSE(afh.isBlacklisted(25));
    TEST_ASSERT_EQUAL(25, afh.getEffectiveChannel(25));
}

int main(int argc, char **argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_afh_init_no_blacklisted);
    RUN_TEST(test_afh_effective_channel_passthrough);
    RUN_TEST(test_afh_blacklist_bad_channels);
    RUN_TEST(test_afh_skip_blacklisted_channel);
    RUN_TEST(test_afh_sync_channel_never_blacklisted);
    RUN_TEST(test_afh_min_active_channels);
    RUN_TEST(test_afh_reset_clears_blacklist);
    RUN_TEST(test_afh_channels_below_threshold_not_blacklisted);
    RUN_TEST(test_afh_channels_at_threshold_blacklisted);
    RUN_TEST(test_afh_set_blacklist_bitmap);
    RUN_TEST(test_afh_set_blacklist_bitmap_protects_sync);
    RUN_TEST(test_afh_skip_wraps_around);
    RUN_TEST(test_afh_skip_consecutive_blacklisted);
    RUN_TEST(test_afh_insufficient_samples_not_blacklisted);
    RUN_TEST(test_afh_evaluate_resets_counters);
    RUN_TEST(test_afh_bitmap_size);
    RUN_TEST(test_afh_out_of_range_channel);
    UNITY_END();

    return 0;
}
