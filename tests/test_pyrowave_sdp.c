// The RTSP ANNOUNCE SDP carries the bitStreamFormat PyroWave was negotiated with
// (100 for the upstream-reserved values, 3 for Vibepollo 2.x) and the PyroWave
// attributes. Links the static library built by CMake into build/:
//   cmake -B build -DBUILD_SHARED_LIBS=OFF && cmake --build build
//   cc -std=gnu99 -Isrc -Ienet/include tests/test_pyrowave_sdp.c build/libmoonlight-common-c.a \
//      build/enet/libenet.a -lssl -lcrypto -lpthread && ./a.out
#include "Limelight-internal.h"

#include <stdio.h>

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { failures++; printf("FAIL: %s\n", msg); } else { printf("ok   %s\n", msg); } } while (0)

static char* sdpFor(int videoFormat, int bitStreamFormat) {
    int length = 0;
    LiInitializeStreamConfiguration(&StreamConfig);
    StreamConfig.width = 1920;
    StreamConfig.height = 1080;
    StreamConfig.fps = 120;
    StreamConfig.bitrate = 400000;
    StreamConfig.packetSize = 1392;
    StreamConfig.supportedVideoFormats = VIDEO_FORMAT_H265 | VIDEO_FORMAT_PYROWAVE | VIDEO_FORMAT_PYROWAVE_HDR10;
    StreamConfig.audioConfiguration = AUDIO_CONFIGURATION_STEREO;
    // A Sunshine-family host (negative fourth version component)
    AppVersionQuad[0] = 7; AppVersionQuad[1] = 1; AppVersionQuad[2] = 431; AppVersionQuad[3] = -1;
    struct sockaddr_in* addr = (struct sockaddr_in*)&RemoteAddr;
    addr->sin_family = AF_INET;
    addr->sin_addr.s_addr = htonl(0xC0A80102);
    VideoPortNumber = 47998;
    AudioPortNumber = 48000;
    NegotiatedVideoFormat = videoFormat;
    NegotiatedPyroWaveBitStreamFormat = bitStreamFormat;
    char* payload = getSdpPayloadForStreamConfig(14, &length);
    if (payload == NULL) {
        return NULL;
    }
    // The payload is length-delimited; make it a C string for strstr
    char* text = malloc(length + 1);
    memcpy(text, payload, length);
    text[length] = '\0';
    free(payload);
    return text;
}

int main(void) {
    char* sdp = sdpFor(VIDEO_FORMAT_PYROWAVE, PYROWAVE_BITSTREAM_FORMAT);
    CHECK(sdp && strstr(sdp, "x-nv-vqos[0].bitStreamFormat:100 \r\n"), "upstream values: bitStreamFormat 100");
    CHECK(sdp && strstr(sdp, "x-ss-video[0].pyrowaveFeatures:1 \r\n"), "record framing requested");
    CHECK(sdp && strstr(sdp, "x-ss-video[0].pyrowaveAdaptiveFec:0 \r\n"), "record framing marker attribute present");
    CHECK(sdp && strstr(sdp, "x-nv-video[0].dynamicRangeMode:0 \r\n"), "8-bit PyroWave is SDR");
    free(sdp);

    sdp = sdpFor(VIDEO_FORMAT_PYROWAVE_HDR10, PYROWAVE_BITSTREAM_FORMAT_LEGACY);
    CHECK(sdp && strstr(sdp, "x-nv-vqos[0].bitStreamFormat:3 \r\n"), "Vibepollo 2.x values: bitStreamFormat 3");
    CHECK(sdp && strstr(sdp, "x-nv-video[0].dynamicRangeMode:1 \r\n"), "10-bit PyroWave asks for 10-bit (mask)");
    free(sdp);

    sdp = sdpFor(VIDEO_FORMAT_H265, 0);
    CHECK(sdp && strstr(sdp, "x-nv-vqos[0].bitStreamFormat:1 \r\n") && !strstr(sdp, "pyrowave"),
          "HEVC fallback: bitStreamFormat 1, no PyroWave attributes");
    free(sdp);

    printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
    return failures ? 1 : 0;
}
