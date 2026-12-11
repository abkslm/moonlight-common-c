#pragma once

// Chooses a PyroWave profile and its wire identifier from what the host offers.
// Header-only and free of global state so it can be unit-tested on its own.
//
// Two sets of wire values exist for the same stream:
//
// - Upstream-reserved (moonlight-common-c 7a4d01a): ServerCodecModeSupport bits
//   SCM_PYROWAVE* (27-30) and x-nv-vqos[0].bitStreamFormat 100. Those bits mean
//   nothing else, so advertising them is enough.
// - Legacy (Vibepollo 2.x, Aurora/Solarflare): SCM_PYROWAVE_LEGACY* (23-26) and
//   bitStreamFormat 3. Upstream Sunshine has since given bit 23 and format 3 to
//   MPEG-2 and bit 25 to H.263+, so the bits only count when the RTSP DESCRIBE
//   names PyroWave ("PYROWAVE/90000" or x-ss-pyrowave.bitstream), which Vibepollo
//   always sends and an MPEG-2/H.263+ host never does.
//
// A host advertising both sets (one moving to the upstream values while keeping
// older clients working) gets the upstream values. Everything else about the stream
// (record framing, RTP layout, FEC, colour) is identical in both.

#include "Limelight.h"

#include <stdbool.h>
#include <string.h>

// Whether a DESCRIBE response names PyroWave.
static inline bool pyroWaveDescribeOffer(const char* sdpPayload) {
    return sdpPayload != NULL &&
           (strstr(sdpPayload, "PYROWAVE/90000") != NULL || strstr(sdpPayload, "x-ss-pyrowave.bitstream") != NULL);
}

// The best PyroWave profile both sides support (10-bit 4:4:4, 10-bit 4:2:0, 8-bit
// 4:4:4, then 8-bit 4:2:0) as a VIDEO_FORMAT_PYROWAVE* value, with its bitStreamFormat
// in *bitStreamFormat; 0 (and *bitStreamFormat 0) when PyroWave can't be used.
static inline int choosePyroWaveFormat(int supportedVideoFormats, int serverCodecModeSupport,
                                       const char* sdpPayload, int* bitStreamFormat) {
    unsigned int modes = (unsigned int)serverCodecModeSupport;
    unsigned int base, chroma444, hdr10, hdr10Chroma444;
    int format;

    *bitStreamFormat = 0;
    if ((supportedVideoFormats & VIDEO_FORMAT_MASK_PYROWAVE) == 0) {
        return 0;
    }

    if (modes & SCM_MASK_PYROWAVE) {
        base = SCM_PYROWAVE;
        chroma444 = SCM_PYROWAVE_444;
        hdr10 = SCM_PYROWAVE_HDR10;
        hdr10Chroma444 = SCM_PYROWAVE_HDR10_444;
        format = PYROWAVE_BITSTREAM_FORMAT;
    }
    else if ((modes & SCM_PYROWAVE_LEGACY) && pyroWaveDescribeOffer(sdpPayload)) {
        base = SCM_PYROWAVE_LEGACY;
        chroma444 = SCM_PYROWAVE_LEGACY_444;
        hdr10 = SCM_PYROWAVE_LEGACY_HDR10;
        hdr10Chroma444 = SCM_PYROWAVE_LEGACY_HDR10_444;
        format = PYROWAVE_BITSTREAM_FORMAT_LEGACY;
    }
    else {
        return 0;
    }

    int chosen = 0;
    if ((modes & hdr10Chroma444) && (supportedVideoFormats & VIDEO_FORMAT_PYROWAVE_HDR10_444)) {
        chosen = VIDEO_FORMAT_PYROWAVE_HDR10_444;
    }
    else if ((modes & hdr10) && (supportedVideoFormats & VIDEO_FORMAT_PYROWAVE_HDR10)) {
        chosen = VIDEO_FORMAT_PYROWAVE_HDR10;
    }
    else if ((modes & chroma444) && (supportedVideoFormats & VIDEO_FORMAT_PYROWAVE_444)) {
        chosen = VIDEO_FORMAT_PYROWAVE_444;
    }
    else if ((modes & base) && (supportedVideoFormats & VIDEO_FORMAT_PYROWAVE)) {
        chosen = VIDEO_FORMAT_PYROWAVE;
    }

    if (chosen != 0) {
        *bitStreamFormat = format;
    }
    return chosen;
}
