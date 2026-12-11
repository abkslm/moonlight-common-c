// PyroWave negotiation across the upstream-reserved and the legacy (Vibepollo 2.x)
// wire values. Standalone: cc -std=c99 -Isrc tests/test_pyrowave_negotiation.c && ./a.out
#include "PyroWaveNegotiation.h"

#include <stdio.h>

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { failures++; printf("FAIL: %s\n", msg); } else { printf("ok   %s\n", msg); } } while (0)

// Upstream Sunshine's legacy codec bits (Limelight.h upstream), not defined in this tree
#define UPSTREAM_SCM_MPEG2 0x00800000
#define UPSTREAM_SCM_H263P 0x02000000
#define UPSTREAM_VIDEO_FORMAT_MPEG2 0x00010000
#define UPSTREAM_VIDEO_FORMAT_H263P 0x00040000

static const char* vibepolloSdp =
    "v=0\r\ns=Vibepollo\r\na=rtpmap:98 AV1/90000\r\na=rtpmap:99 PYROWAVE/90000\r\na=x-ss-pyrowave.bitstream:186f0393\r\n";
static const char* bitstreamOnlySdp = "v=0\r\na=x-ss-pyrowave.bitstream:186f0393\r\n";
static const char* mpeg2Sdp = "v=0\r\na=rtpmap:32 MPV/90000\r\na=rtpmap:96 H263-1998/90000\r\n";
static const char* plainSdp = "v=0\r\na=rtpmap:98 AV1/90000\r\n";

int main(void) {
    const int base = SCM_H264 | SCM_HEVC | SCM_HEVC_MAIN10 | SCM_AV1_MAIN8;
    const int wantsAll = VIDEO_FORMAT_H264 | VIDEO_FORMAT_H265 | VIDEO_FORMAT_PYROWAVE | VIDEO_FORMAT_PYROWAVE_444 |
                         VIDEO_FORMAT_PYROWAVE_HDR10 | VIDEO_FORMAT_PYROWAVE_HDR10_444;
    const int wants8bit = VIDEO_FORMAT_H264 | VIDEO_FORMAT_H265 | VIDEO_FORMAT_PYROWAVE;
    int bsf;
    int f;

    // Client-local values: no overlap with the other codecs or upstream's MPEG-2/H.263+
    CHECK((VIDEO_FORMAT_MASK_PYROWAVE & (VIDEO_FORMAT_MASK_H264 | VIDEO_FORMAT_MASK_H265 | VIDEO_FORMAT_MASK_AV1 |
                                         UPSTREAM_VIDEO_FORMAT_MPEG2 | UPSTREAM_VIDEO_FORMAT_H263P)) == 0,
          "VIDEO_FORMAT_PYROWAVE* overlap no other codec, upstream MPEG-2/H.263+ included");
    CHECK(VIDEO_FORMAT_PYROWAVE == 0x01000000 && VIDEO_FORMAT_MASK_PYROWAVE == 0x0F000000,
          "VIDEO_FORMAT_PYROWAVE* are upstream's reserved values");
    CHECK((VIDEO_FORMAT_MASK_10BIT & (VIDEO_FORMAT_PYROWAVE_HDR10 | VIDEO_FORMAT_PYROWAVE_HDR10_444)) ==
              (VIDEO_FORMAT_PYROWAVE_HDR10 | VIDEO_FORMAT_PYROWAVE_HDR10_444) &&
          !(VIDEO_FORMAT_MASK_10BIT & (VIDEO_FORMAT_PYROWAVE | VIDEO_FORMAT_PYROWAVE_444)),
          "the 10-bit mask covers exactly the PyroWave HDR10 profiles");
    CHECK((VIDEO_FORMAT_MASK_YUV444 & VIDEO_FORMAT_MASK_PYROWAVE) == (VIDEO_FORMAT_PYROWAVE_444 | VIDEO_FORMAT_PYROWAVE_HDR10_444),
          "the 4:4:4 mask covers exactly the PyroWave 4:4:4 profiles");
    CHECK((VIDEO_FORMAT_MASK_10BIT & 0xFFFF) == 0xAA00 && (VIDEO_FORMAT_MASK_YUV444 & 0xFFFF) == 0xCC04,
          "the masks are unchanged for H.264/HEVC/AV1");
    CHECK(SCM_PYROWAVE == 0x08000000 && SCM_PYROWAVE_HDR10_444 == 0x40000000 && SCM_PYROWAVE_LEGACY == UPSTREAM_SCM_MPEG2 &&
          SCM_PYROWAVE_LEGACY_HDR10 == UPSTREAM_SCM_H263P,
          "SCM values: upstream bits 27-30, legacy bits 23-26 (which overlap upstream MPEG-2/H.263+)");
    CHECK(!(SCM_MASK_10BIT & SCM_MASK_PYROWAVE_LEGACY) && !(SCM_MASK_YUV444 & SCM_MASK_PYROWAVE_LEGACY),
          "legacy bits stay out of the 10-bit and 4:4:4 SCM masks");

    // Vibepollo 2.x today: legacy bits + DESCRIBE marker -> legacy values, bitStreamFormat 3
    f = choosePyroWaveFormat(wantsAll, base | SCM_PYROWAVE_LEGACY | SCM_PYROWAVE_LEGACY_444 | SCM_PYROWAVE_LEGACY_HDR10 |
                             SCM_PYROWAVE_LEGACY_HDR10_444, vibepolloSdp, &bsf);
    CHECK(f == VIDEO_FORMAT_PYROWAVE_HDR10_444 && bsf == PYROWAVE_BITSTREAM_FORMAT_LEGACY, "Vibepollo 2.x: best profile, format 3");
    f = choosePyroWaveFormat(wants8bit, base | SCM_PYROWAVE_LEGACY | SCM_PYROWAVE_LEGACY_444, vibepolloSdp, &bsf);
    CHECK(f == VIDEO_FORMAT_PYROWAVE && bsf == 3, "Vibepollo 2.x, 8-bit 4:2:0 client");
    f = choosePyroWaveFormat(wantsAll, base | SCM_PYROWAVE_LEGACY | SCM_PYROWAVE_LEGACY_HDR10, bitstreamOnlySdp, &bsf);
    CHECK(f == VIDEO_FORMAT_PYROWAVE_HDR10 && bsf == 3, "the bitstream attribute alone counts as a DESCRIBE offer");
    f = choosePyroWaveFormat(wantsAll, base | SCM_PYROWAVE_LEGACY, plainSdp, &bsf);
    CHECK(f == 0 && bsf == 0, "legacy bit without a DESCRIBE offer is not PyroWave");

    // Upstream Sunshine with MPEG-2 / H.263+: same bits, no PyroWave
    f = choosePyroWaveFormat(wantsAll, base | UPSTREAM_SCM_MPEG2 | UPSTREAM_SCM_H263P, mpeg2Sdp, &bsf);
    CHECK(f == 0 && bsf == 0, "an MPEG-2/H.263+ host is never taken for PyroWave");

    // A host on the upstream-reserved values (no DESCRIBE marker needed)
    f = choosePyroWaveFormat(wantsAll, base | SCM_PYROWAVE | SCM_PYROWAVE_HDR10, plainSdp, &bsf);
    CHECK(f == VIDEO_FORMAT_PYROWAVE_HDR10 && bsf == PYROWAVE_BITSTREAM_FORMAT, "upstream values: best profile, format 100");
    f = choosePyroWaveFormat(wants8bit, base | SCM_PYROWAVE | SCM_PYROWAVE_444 | SCM_PYROWAVE_HDR10_444, vibepolloSdp, &bsf);
    CHECK(f == VIDEO_FORMAT_PYROWAVE && bsf == 100, "upstream values, 8-bit 4:2:0 client");
    f = choosePyroWaveFormat(wantsAll, base | SCM_PYROWAVE | SCM_PYROWAVE_444 | SCM_PYROWAVE_HDR10 | SCM_PYROWAVE_HDR10_444 |
                             UPSTREAM_SCM_MPEG2, mpeg2Sdp, &bsf);
    CHECK(f == VIDEO_FORMAT_PYROWAVE_HDR10_444 && bsf == 100, "upstream values next to MPEG-2: PyroWave with format 100");

    // A host advertising both (moving to upstream values, keeping old clients): upstream wins
    f = choosePyroWaveFormat(wantsAll, base | SCM_PYROWAVE | SCM_PYROWAVE_444 | SCM_PYROWAVE_LEGACY | SCM_PYROWAVE_LEGACY_444 |
                             SCM_PYROWAVE_LEGACY_HDR10 | SCM_PYROWAVE_LEGACY_HDR10_444, vibepolloSdp, &bsf);
    CHECK(f == VIDEO_FORMAT_PYROWAVE_444 && bsf == 100, "both sets: the upstream bits and format 100 decide");

    // Client not asking for PyroWave, or no common profile
    f = choosePyroWaveFormat(VIDEO_FORMAT_H264 | VIDEO_FORMAT_H265, base | SCM_PYROWAVE | SCM_PYROWAVE_LEGACY, vibepolloSdp, &bsf);
    CHECK(f == 0 && bsf == 0, "a client that didn't ask for PyroWave never gets it");
    f = choosePyroWaveFormat(VIDEO_FORMAT_PYROWAVE_HDR10, base | SCM_PYROWAVE, plainSdp, &bsf);
    CHECK(f == 0 && bsf == 0, "no mutual profile: no PyroWave");
    f = choosePyroWaveFormat(wantsAll, base | SCM_PYROWAVE_LEGACY, NULL, &bsf);
    CHECK(f == 0, "no DESCRIBE payload: no legacy PyroWave");

    printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
    return failures ? 1 : 0;
}
