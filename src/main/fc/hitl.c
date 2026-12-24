/*
 * This file is part of Betaflight.
 *
 * Betaflight is free software. You can redistribute this software
 * and/or modify this software under the terms of the GNU General
 * Public License as published by the Free Software Foundation,
 * either version 3 of the License, or (at your option) any later
 * version.
 *
 * Betaflight is distributed in the hope that they will be
 * useful, but WITHOUT ANY WARRANTY; without even the implied
 * warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this software.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 */

// Hardware in the loop (POLOT): see hitl.h.

#include <math.h>
#include <string.h>

#include "platform.h"

#ifdef USE_HITL

#include "common/maths.h"
#include "drivers/motor.h"
#include "drivers/persistent.h"
#include "drivers/serial_usb_vcp.h"
#include "drivers/system.h"
#include "drivers/time.h"
#include "fc/core.h"
#include "fc/runtime_config.h"
#include "flight/mixer.h"
#include "pg/motor.h"
#include "rx/rx.h"
#include "sensors/gyro.h"

#ifdef USE_DSHOT
#include "drivers/dshot.h"
#endif

#include "fc/hitl.h"

#ifdef USE_VIRTUAL_BARO
#include "drivers/barometer/barometer_virtual.h"
#endif
#ifdef USE_VIRTUAL_GPS
#include "io/gps_virtual.h"
#endif

#define HITL_STALE_US        100000
// How far the gyro is carried on past its frame's time.
#define HITL_EXTRAPOLATE_US  1500
// A board-to-simulator clock offset this much above the one kept is taken
// for a new start (the simulator paused, or restarted), not for lateness.
#define HITL_RESYNC_US       50000
// The kept offset creeps up by 1 us every this many frames (64 us a second
// at 1 kHz): the board's clock may run faster than the simulator's.
#define HITL_OFFSET_CREEP    16

// Written by the MSP task, read by the gyro, accelerometer, battery and
// PID tasks: one scheduler, no preemption between them.
static struct {
    timeUs_t receivedUs;  // board time of the latest frame; 0 before one
    uint32_t simTimeUs;
    bool hold;
    float gyro[3];
    float gyroRate[3];
    float acc[3];
    float rpm[HITL_MAX_MOTORS];
    uint8_t rpmCount;
    bool battery;
    float voltage;
    float current;
    // Vibration and noise, when sent: the board shakes the true values.
    bool shaking;
    float referenceRpm;
    float gyroVibration[6];
    float accVibration[6];
    float gyroNoise;
    float accNoise;
    // The barometer and the GPS, when sent (applied as they come).
    bool pressureSent;
    float pressure;
    bool gpsSent;
    int32_t gpsLat, gpsLon, gpsAltCm;
    int16_t gpsVel[3];
    uint16_t gpsSpeed, gpsCourse;
    uint8_t gpsFix, gpsSats;
    uint16_t gpsHAcc, gpsVAcc;
} in;

// Board time minus simulator time, us: the least seen lately (the frames
// that came quickest), so that the gyro is carried on from when its frame
// was made rather than from when it happened to arrive.
static int32_t offsetUs;
static bool offsetKnown;
static unsigned framesSinceCreep;

static float motorOut[HITL_MAX_MOTORS];
static uint8_t motorOutCount;

// The motors' turning (radians) for the vibration, and its latest cosine
// and sine sums, each motor weighed by its speed squared.
static float motorAngle[HITL_MAX_MOTORS];
static float shakeCos;
static float shakeSin;
static timeUs_t lastGyroUs;
static timeUs_t lastAccUs;
static uint32_t noiseState = 0x9E3779B9;

#ifdef USE_HITL_FLIGHT
#define HITL_BOOT_REQUEST 0x4C544948U // "HITL"
// Left while in hardware in the loop, and until the power is cut.
#define HITL_BEEN_THERE   0x4B534544U // "DESK"

static bool mode = false;
static bool onDesk = false;

bool hitlMode(void)
{
    return mode;
}

void hitlBoot(void)
{
    // Good for this run only: the next reset, of whatever kind, flies. But a
    // board that was in the loop and has only been restarted since (by a
    // save, say) is still on the desk, its pilot at the radio: it is not to
    // arm until its power has been cut, which clears this.
    const uint32_t kept = persistentObjectRead(PERSISTENT_OBJECT_HITL);
    mode = kept == HITL_BOOT_REQUEST;
    onDesk = mode || kept == HITL_BEEN_THERE;
    persistentObjectWrite(PERSISTENT_OBJECT_HITL, onDesk ? HITL_BEEN_THERE : 0);
}

bool hitlOnDesk(void)
{
    return onDesk && !mode;
}

void hitlRestart(void)
{
    if (ARMING_FLAG(ARMED)) {
        return;
    }
    motorShutdown();
    persistentObjectWrite(PERSISTENT_OBJECT_HITL, HITL_BOOT_REQUEST);
    systemReset();
}

// Whether what is left of a request of version 0 asks for that, and it may be.
static bool restartAsked(sbuf_t *src)
{
    return sbufBytesRemaining(src) >= 4 && sbufReadU32(src) == HITL_BOOT_REQUEST
        && !hitlMode() && !ARMING_FLAG(ARMED) && usbVcpIsConnected();
}
#else
void hitlRestart(void)
{
}
#endif

static bool fresh(void)
{
    return in.receivedUs != 0 && cmpTimeUs(micros(), in.receivedUs) < HITL_STALE_US;
}

bool hitlHeard(void)
{
    return fresh();
}

bool hitlHeld(void)
{
    return fresh() && in.hold;
}

bool hitlActive(void)
{
    return fresh() && !in.hold;
}

// Normal, mean 0 and variance 1 (near enough: four uniforms).
static float gaussian(void)
{
    float sum = 0;
    for (int i = 0; i < 4; i++) {
        noiseState ^= noiseState << 13;
        noiseState ^= noiseState >> 17;
        noiseState ^= noiseState << 5;
        sum += (noiseState >> 8) * (1.0f / 16777216.0f);
    }
    return (sum - 2.0f) * 1.7320508f;
}

// Seconds since `*last`, which becomes now; at most 10 ms.
static float sinceLast(timeUs_t *last, timeUs_t now)
{
    const float dt = *last ? constrainf(cmpTimeUs(now, *last), 0, 10000) * 1e-6f : 0;
    *last = now;
    return dt;
}

bool hitlGyro(float rates[3])
{
    if (!fresh()) {
        return false;
    }
    if (in.hold) {
        // The craft stands still.
        rates[0] = rates[1] = rates[2] = 0;
        return true;
    }
    const timeUs_t now = micros();
    // From the frame's own time, by the kept offset.
    const int32_t sinceFrame = (int32_t)(now - (in.simTimeUs + (uint32_t)offsetUs));
    const float dt = constrainf(sinceFrame, 0, HITL_EXTRAPOLATE_US) * 1e-6f;
    for (int axis = 0; axis < 3; axis++) {
        rates[axis] = in.gyro[axis] + in.gyroRate[axis] * dt;
    }
    const float step = sinceLast(&lastGyroUs, now);
    if (in.shaking && step > 0) {
        shakeCos = 0;
        shakeSin = 0;
        for (unsigned m = 0; m < in.rpmCount; m++) {
            float angle = motorAngle[m] + in.rpm[m] * (2 * M_PIf / 60.0f) * step;
            while (angle > M_PIf) {
                angle -= 2 * M_PIf;
            }
            motorAngle[m] = angle;
            const float strength = sq(in.rpm[m] / in.referenceRpm);
            shakeCos += strength * cos_approx(angle);
            shakeSin += strength * sin_approx(angle);
        }
        // White noise of the density sent, at this sample rate.
        const float sigma = in.gyroNoise * sqrtf(0.5f / step);
        for (int axis = 0; axis < 3; axis++) {
            rates[axis] += in.gyroVibration[2 * axis] * shakeCos + in.gyroVibration[2 * axis + 1] * shakeSin
                + sigma * gaussian();
        }
    }
    return true;
}

bool hitlAcc(float acc[3])
{
    if (!fresh()) {
        return false;
    }
    memcpy(acc, in.acc, sizeof(in.acc));
    if (in.hold) {
        return true;
    }
    const float step = sinceLast(&lastAccUs, micros());
    if (in.shaking && step > 0) {
        const float sigma = in.accNoise * sqrtf(0.5f / step);
        for (int axis = 0; axis < 3; axis++) {
            acc[axis] += in.accVibration[2 * axis] * shakeCos + in.accVibration[2 * axis + 1] * shakeSin
                + sigma * gaussian();
        }
    }
    return true;
}

bool hitlErpm(unsigned motor, uint32_t *erpm)
{
    if (!fresh() || motor >= in.rpmCount) {
        return false;
    }
#ifdef USE_DSHOT
    // As the ESC counts it: electrical turns (pole pairs a turn), in 100s.
    const float e = fmaxf(in.rpm[motor], 0) * (motorConfig()->motorPoleCount / 2.0f) / 100.0f;
    *erpm = (uint32_t)lrintf(fminf(e, 65535));
    return true;
#else
    UNUSED(erpm);
    return false;
#endif
}

bool hitlBattery(float *voltage, float *current)
{
    if (!fresh() || !in.battery) {
        return false;
    }
    *voltage = in.voltage;
    *current = in.current;
    return true;
}

void hitlMotorsWritten(const float *values, unsigned count)
{
    motorOutCount = MIN(count, HITL_MAX_MOTORS);
    memcpy(motorOut, values, motorOutCount * sizeof(float));
}

// The virtual motor device: the mixer's outputs go to the simulator, and
// nothing anywhere reaches a motor pin.
static void motorPostInitHitl(void)
{
}

static bool motorEnableHitl(void)
{
    return true;
}

static void motorDisableHitl(void)
{
}

static bool motorIsEnabledHitl(unsigned index)
{
    UNUSED(index);
    return true;
}

static bool motorDecodeTelemetryHitl(void)
{
    return true;
}

static void motorWriteHitl(uint8_t index, float value)
{
    if (index < HITL_MAX_MOTORS) {
        motorOut[index] = value;
    }
}

static void motorWriteIntHitl(uint8_t index, uint16_t value)
{
    // DShot commands (beeper, spin direction, ...): there is no ESC.
    UNUSED(index);
    UNUSED(value);
}

static void motorUpdateCompleteHitl(void)
{
}

static void motorShutdownHitl(void)
{
}

static void motorRequestTelemetryHitl(unsigned index)
{
    UNUSED(index);
}

static float motorConvertFromExternalHitl(uint16_t value)
{
#ifdef USE_DSHOT
    return dshotConvertFromExternal(value);
#else
    return value;
#endif
}

static uint16_t motorConvertToExternalHitl(float value)
{
#ifdef USE_DSHOT
    return dshotConvertToExternal(value);
#else
    return lrintf(value);
#endif
}

static const motorVTable_t motorHitlVTable = {
    .postInit = motorPostInitHitl,
    .enable = motorEnableHitl,
    .disable = motorDisableHitl,
    .isMotorEnabled = motorIsEnabledHitl,
    .decodeTelemetry = motorDecodeTelemetryHitl,
    .write = motorWriteHitl,
    .writeInt = motorWriteIntHitl,
    .updateComplete = motorUpdateCompleteHitl,
    .convertExternalToMotor = motorConvertFromExternalHitl,
    .convertMotorToExternal = motorConvertToExternalHitl,
    .shutdown = motorShutdownHitl,
    .requestTelemetry = motorRequestTelemetryHitl,
    .isMotorIdle = NULL,
    .getMotorIO = NULL,
    .releaseMotorIO = NULL,
    .reinstateMotorIO = NULL,
};

bool hitlMotorDevInit(motorDevice_t *device, unsigned motorCount)
{
    device->vTable = &motorHitlVTable;
    device->count = motorCount;
#ifdef USE_DSHOT
    // What the DShot drivers would have set: the telemetry is the
    // simulator's.
    dshotMotorCount = motorCount;
#ifdef USE_DSHOT_TELEMETRY
    useDshotTelemetry = motorConfig()->dev.useDshotTelemetry;
#endif
#endif
    return true;
}

static float readFloat(sbuf_t *src)
{
    float f;
    sbufReadData(src, &f, sizeof(f));
    return f;
}

static bool readFloats(sbuf_t *src, float *out, int count)
{
    bool finite = true;
    for (int i = 0; i < count; i++) {
        out[i] = readFloat(src);
        finite &= isfinite(out[i]);
    }
    return finite;
}

// How the board is set up, for the simulator to check (version 0).
static void writeSetup(sbuf_t *dst)
{
#ifdef USE_DSHOT
    sbufWriteU8(dst, isMotorProtocolDshot());
#else
    sbufWriteU8(dst, 0);
#endif
    sbufWriteU8(dst, getMotorCount());
    sbufWriteU8(dst, motorConfig()->dev.useDshotTelemetry);
    sbufWriteU16(dst, gyro.sampleLooptime ? 1000000 / gyro.sampleLooptime : 0);
    sbufWriteU16(dst, gyro.targetLooptime ? 1000000 / gyro.targetLooptime : 0);
    sbufWriteU8(dst, motorConfig()->motorPoleCount);
    sbufWriteU8(dst, 0); // see hitl.h
#ifdef USE_HITL_FLIGHT
    sbufWriteU8(dst, hitlMode() ? 2 : 1);
#else
    sbufWriteU8(dst, 0);
#endif
}

// The request, into `frame`; false if it is short or not finite.
static bool readRequest(sbuf_t *src, typeof(in) *frame)
{
    if (sbufBytesRemaining(src) < 1 + 4 + 9 * 4 + 1) {
        return false;
    }
    frame->hold = sbufReadU8(src) & HITL_REQUEST_HOLD;
    frame->simTimeUs = sbufReadU32(src);
    bool ok = readFloats(src, frame->gyro, 3);
    ok &= readFloats(src, frame->gyroRate, 3);
    ok &= readFloats(src, frame->acc, 3);
    const unsigned count = sbufReadU8(src);
    if (count > HITL_MAX_MOTORS || sbufBytesRemaining(src) < (int)(4 * count)) {
        return false;
    }
    frame->rpmCount = count;
    ok &= readFloats(src, frame->rpm, count);
    frame->battery = sbufBytesRemaining(src) >= 2 * 4;
    if (frame->battery) {
        float battery[2];
        ok &= readFloats(src, battery, 2);
        frame->voltage = battery[0];
        frame->current = battery[1];
    }
    frame->shaking = sbufBytesRemaining(src) >= (1 + 6 + 6 + 2) * 4;
    if (frame->shaking) {
        ok &= readFloats(src, &frame->referenceRpm, 1);
        ok &= readFloats(src, frame->gyroVibration, 6);
        ok &= readFloats(src, frame->accVibration, 6);
        ok &= readFloats(src, &frame->gyroNoise, 1);
        ok &= readFloats(src, &frame->accNoise, 1);
        frame->shaking = frame->referenceRpm > 0;
    }
    frame->pressureSent = sbufBytesRemaining(src) >= 4;
    if (frame->pressureSent) {
        ok &= readFloats(src, &frame->pressure, 1);
    }
    frame->gpsSent = sbufBytesRemaining(src) >= HITL_GPS_BYTES;
    if (frame->gpsSent) {
        frame->gpsLat = (int32_t)sbufReadU32(src);
        frame->gpsLon = (int32_t)sbufReadU32(src);
        frame->gpsAltCm = (int32_t)sbufReadU32(src);
        for (int i = 0; i < 3; i++) {
            frame->gpsVel[i] = (int16_t)sbufReadU16(src);
        }
        frame->gpsSpeed = sbufReadU16(src);
        frame->gpsCourse = sbufReadU16(src);
        frame->gpsFix = sbufReadU8(src);
        frame->gpsSats = sbufReadU8(src);
        frame->gpsHAcc = sbufReadU16(src);
        frame->gpsVAcc = sbufReadU16(src);
    }
    return ok;
}

// The barometer and the GPS of a frame taken, into Betaflight's virtual
// ones. A GPS with no fix is not passed on, and goes stale as one that has
// lost its satellites would.
static void takeNavigation(const typeof(in) *frame)
{
#ifdef USE_VIRTUAL_BARO
    if (frame->pressureSent && frame->pressure > 0) {
        virtualBaroSet(lrintf(frame->pressure), 2500);
    }
#endif
#ifdef USE_VIRTUAL_GPS
    if (frame->gpsSent && frame->gpsFix >= 2) {
        const float n = frame->gpsVel[0] * 0.01f, e = frame->gpsVel[1] * 0.01f, d = frame->gpsVel[2] * 0.01f;
        setVirtualGPS(frame->gpsLat * 1e-7, frame->gpsLon * 1e-7, frame->gpsAltCm * 0.01,
            frame->gpsSpeed * 0.01, sqrtf(n * n + e * e + d * d), frame->gpsCourse * 0.1, n, e, d);
        setVirtualGPSAccuracy(frame->gpsSats, frame->gpsHAcc * 10U, frame->gpsVAcc * 10U);
    }
#endif
#if !defined(USE_VIRTUAL_BARO) && !defined(USE_VIRTUAL_GPS)
    UNUSED(frame);
#endif
}

// The offset of the board's clock from the simulator's, from a frame made
// at `simTimeUs` and taken in at `now`.
static void keepOffset(uint32_t simTimeUs, timeUs_t now)
{
    const int32_t sample = (int32_t)(now - simTimeUs);
    if (!offsetKnown || sample < offsetUs || sample - offsetUs > HITL_RESYNC_US) {
        offsetUs = sample;
        offsetKnown = true;
        framesSinceCreep = 0;
    } else if (++framesSinceCreep >= HITL_OFFSET_CREEP) {
        offsetUs++;
        framesSinceCreep = 0;
    }
}

bool hitlProcessMsp(sbuf_t *src, sbuf_t *dst)
{
    const uint8_t version = sbufReadU8(src);
    sbufWriteU8(dst, HITL_VERSION);
    if (version == 0) {
        writeSetup(dst);
#ifdef USE_HITL_FLIGHT
        return restartAsked(src);
#else
        return false;
#endif
    }
    if (version != HITL_VERSION) {
        return false;
    }
    const timeUs_t now = micros();
    static typeof(in) frame;
#ifdef USE_HITL_FLIGHT
    if (!hitlMode() && !ARMING_FLAG(ARMED)) {
        // A simulator talks to it: on a desk, whatever came before.
        onDesk = true;
    }
#endif
    // Nothing at all is taken from a simulator by a board that flies.
    const bool taken = hitlMode() && readRequest(src, &frame);
    if (taken) {
        frame.receivedUs = now ? now : 1;
        in = frame;
        keepOffset(in.simTimeUs, now);
        takeNavigation(&frame);
    }

    uint8_t flags = 0;
    if (ARMING_FLAG(ARMED)) {
        flags |= HITL_FLAG_ARMED;
    }
    if (hitlHeard()) {
        flags |= HITL_FLAG_ACTIVE;
    }
    if (!taken) {
        flags |= HITL_FLAG_REFUSED;
    }
    if (ARMING_FLAG(ARMED) && isCrashFlipModeActive()) {
        flags |= HITL_FLAG_REVERSED;
    }
    sbufWriteU8(dst, flags);
    sbufWriteU32(dst, frame.simTimeUs);
    sbufWriteU32(dst, now);
    sbufWriteU32(dst, getArmingDisableFlags());
    sbufWriteU8(dst, motorOutCount);
    for (unsigned i = 0; i < motorOutCount; i++) {
        sbufWriteU16(dst, (uint16_t)lrintf(constrainf(motorOut[i], 0, 65535)));
    }
    // What the simulator would otherwise ask for over MSP, with requests of
    // its own between these frames (which delayed them).
    uint8_t modes = 0;
    if (FLIGHT_MODE(ANGLE_MODE)) {
        modes |= HITL_MODE_ANGLE;
    }
    if (FLIGHT_MODE(HORIZON_MODE)) {
        modes |= HITL_MODE_HORIZON;
    }
    sbufWriteU8(dst, modes);
    const unsigned channels = MIN((unsigned)rxRuntimeState.channelCount, HITL_CHANNELS);
    sbufWriteU8(dst, channels);
    for (unsigned i = 0; i < channels; i++) {
        const float us = rcNormToUs(rcGetChannel(i));
        if (i < HITL_FULL_CHANNELS) {
            sbufWriteU16(dst, lrintf(us));
        } else {
            sbufWriteU8(dst, (uint8_t)lrintf(constrainf((us - 1000) / 4, 0, 250)));
        }
    }
    return false;
}

#endif // USE_HITL
