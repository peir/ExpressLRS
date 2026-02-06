#pragma once

#include <cstdint>
#include <cstring>

// Maximum number of channels in any regulatory domain (ISM2G4 = 80)
#define AFH_MAX_CHANNELS 80

// Minimum percentage of channels that must remain active.
// Regulatory (FCC) requires minimum hopping across enough channels;
// keeping at least 25% active provides a safety margin.
#define AFH_MIN_ACTIVE_PERCENT 25

// Minimum number of packets observed on a channel before it can be
// considered for blacklisting (prevents blacklisting unseen channels).
#define AFH_MIN_SAMPLES 10

// Packet success rate (0-100) below which a channel is blacklisted.
#define AFH_BLACKLIST_THRESHOLD 50

// Size of the blacklist bitmap in bytes
#define AFH_BITMAP_SIZE ((AFH_MAX_CHANNELS + 7) / 8)

/**
 * Adaptive Frequency Hopping (AFH) for high-interference environments.
 *
 * Tracks per-channel packet success rates and maintains a blacklist
 * bitmap of jammed/noisy channels. The skip logic deterministically
 * remaps blacklisted channel indices to the next available clean channel,
 * so both TX and RX produce identical results given the same bitmap.
 *
 * Integration flow:
 *   1. RX calls recordSuccess/recordFailure per packet slot
 *   2. RX calls evaluate() periodically to rebuild the blacklist
 *   3. RX sends blacklist bitmap to TX via telemetry
 *   4. Both sides use getEffectiveChannel() in FHSS freq lookups
 */
class AdaptiveFreqHopping
{
public:
    /**
     * Initialize with the number of channels in the current regulatory domain
     * and the sync channel index that must never be blacklisted.
     */
    void init(uint8_t channelCount, uint8_t syncChannel);

    /** Reset all statistics and clear the blacklist */
    void reset();

    /** Record a successful packet reception on the given channel index */
    void recordSuccess(uint8_t channelIdx);

    /** Record a missed/failed packet on the given channel index */
    void recordFailure(uint8_t channelIdx);

    /**
     * Evaluate per-channel quality and rebuild the blacklist.
     * Call periodically (e.g. every few hundred packets).
     * Resets the per-channel counters after evaluation.
     */
    void evaluate();

    /** Returns true if the given channel is currently blacklisted */
    bool isBlacklisted(uint8_t channelIdx) const;

    /**
     * Core skip logic: given a channel index from the FHSS sequence,
     * returns the same index if it's not blacklisted, or the next
     * non-blacklisted channel index (wrapping around).
     * Deterministic — same bitmap produces same mapping on TX and RX.
     */
    uint8_t getEffectiveChannel(uint8_t channelIdx) const;

    /** Number of channels not currently blacklisted */
    uint8_t getActiveChannelCount() const;

    /** True if any channels are currently blacklisted */
    bool isActive() const;

    /** Get pointer to the blacklist bitmap (for sending via telemetry) */
    const uint8_t *getBlacklistBitmap() const { return blacklist; }

    /** Size of the blacklist bitmap in bytes for the current channel count */
    uint8_t getBlacklistBitmapSize() const { return (numChannels + 7) / 8; }

    /** Apply a blacklist bitmap received from the other side (TX applies RX's bitmap) */
    void setBlacklistBitmap(const uint8_t *bitmap, uint8_t size);

private:
    uint8_t numChannels = 0;
    uint8_t syncChan = 0;
    uint8_t minActiveChannels = 2;

    // Per-channel packet counters
    uint16_t successCount[AFH_MAX_CHANNELS];
    uint16_t totalCount[AFH_MAX_CHANNELS];

    // Blacklist bitmap: bit set = channel is blacklisted
    uint8_t blacklist[AFH_BITMAP_SIZE];

    void setBlacklistedBit(uint8_t channelIdx, bool blocked);
};

extern AdaptiveFreqHopping AFH;
