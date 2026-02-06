#include "AFH.h"

AdaptiveFreqHopping AFH;

void AdaptiveFreqHopping::init(uint8_t channelCount, uint8_t syncChannel)
{
    numChannels = channelCount > AFH_MAX_CHANNELS ? AFH_MAX_CHANNELS : channelCount;
    syncChan = syncChannel;
    minActiveChannels = (numChannels * AFH_MIN_ACTIVE_PERCENT) / 100;
    if (minActiveChannels < 2)
    {
        minActiveChannels = 2;
    }
    reset();
}

void AdaptiveFreqHopping::reset()
{
    memset(successCount, 0, sizeof(successCount));
    memset(totalCount, 0, sizeof(totalCount));
    memset(blacklist, 0, sizeof(blacklist));
}

void AdaptiveFreqHopping::recordSuccess(uint8_t channelIdx)
{
    if (channelIdx < numChannels)
    {
        successCount[channelIdx]++;
        totalCount[channelIdx]++;
    }
}

void AdaptiveFreqHopping::recordFailure(uint8_t channelIdx)
{
    if (channelIdx < numChannels)
    {
        totalCount[channelIdx]++;
    }
}

void AdaptiveFreqHopping::evaluate()
{
    // Count how many channels would be blacklisted
    uint8_t wouldBlacklist = 0;
    for (uint8_t i = 0; i < numChannels; i++)
    {
        if (i == syncChan)
        {
            continue; // sync channel is never blacklisted
        }
        if (totalCount[i] >= AFH_MIN_SAMPLES)
        {
            uint8_t rate = (uint8_t)((uint32_t)successCount[i] * 100 / totalCount[i]);
            if (rate < AFH_BLACKLIST_THRESHOLD)
            {
                wouldBlacklist++;
            }
        }
    }

    // Cap blacklisting to preserve minimum active channel count
    uint8_t maxBlacklistable = numChannels - minActiveChannels;
    if (maxBlacklistable < 1)
    {
        maxBlacklistable = 0;
    }

    // Clear and rebuild the blacklist
    memset(blacklist, 0, sizeof(blacklist));

    uint8_t blacklisted = 0;
    for (uint8_t i = 0; i < numChannels; i++)
    {
        if (i == syncChan)
        {
            continue; // never blacklist sync channel
        }
        if (blacklisted >= maxBlacklistable)
        {
            break;
        }
        if (totalCount[i] >= AFH_MIN_SAMPLES)
        {
            uint8_t rate = (uint8_t)((uint32_t)successCount[i] * 100 / totalCount[i]);
            if (rate < AFH_BLACKLIST_THRESHOLD)
            {
                setBlacklistedBit(i, true);
                blacklisted++;
            }
        }
    }

    // Reset counters for the next evaluation window
    memset(successCount, 0, sizeof(successCount));
    memset(totalCount, 0, sizeof(totalCount));
}

bool AdaptiveFreqHopping::isBlacklisted(uint8_t channelIdx) const
{
    if (channelIdx >= numChannels)
    {
        return false;
    }
    return (blacklist[channelIdx / 8] >> (channelIdx % 8)) & 1;
}

void AdaptiveFreqHopping::setBlacklistedBit(uint8_t channelIdx, bool blocked)
{
    if (channelIdx >= numChannels)
    {
        return;
    }
    if (blocked)
    {
        blacklist[channelIdx / 8] |= (1 << (channelIdx % 8));
    }
    else
    {
        blacklist[channelIdx / 8] &= ~(1 << (channelIdx % 8));
    }
}

uint8_t AdaptiveFreqHopping::getEffectiveChannel(uint8_t channelIdx) const
{
    if (channelIdx >= numChannels || !isBlacklisted(channelIdx))
    {
        return channelIdx;
    }

    // Walk forward through channels to find the next non-blacklisted one
    for (uint8_t offset = 1; offset < numChannels; offset++)
    {
        uint8_t candidate = (channelIdx + offset) % numChannels;
        if (!isBlacklisted(candidate))
        {
            return candidate;
        }
    }

    // All channels blacklisted — should never happen due to min active check
    return channelIdx;
}

uint8_t AdaptiveFreqHopping::getActiveChannelCount() const
{
    uint8_t active = 0;
    for (uint8_t i = 0; i < numChannels; i++)
    {
        if (!isBlacklisted(i))
        {
            active++;
        }
    }
    return active;
}

bool AdaptiveFreqHopping::isActive() const
{
    uint8_t bitmapBytes = (numChannels + 7) / 8;
    for (uint8_t i = 0; i < bitmapBytes; i++)
    {
        if (blacklist[i] != 0)
        {
            return true;
        }
    }
    return false;
}

void AdaptiveFreqHopping::setBlacklistBitmap(const uint8_t *bitmap, uint8_t size)
{
    memset(blacklist, 0, sizeof(blacklist));
    uint8_t copySize = (numChannels + 7) / 8;
    if (size < copySize)
    {
        copySize = size;
    }
    memcpy(blacklist, bitmap, copySize);

    // Ensure sync channel is never blacklisted, even from received bitmap
    setBlacklistedBit(syncChan, false);
}
