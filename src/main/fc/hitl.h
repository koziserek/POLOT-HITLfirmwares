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

/*
 * Hardware in the loop (POLOT): the flight controller flies a simulated
 * craft. A simulator on the USB port sends, about once a millisecond, what
 * the craft's gyro and accelerometer would read and how fast its motors
 * turn (MSP2_POLOT_HITL); the board puts these in place of its own sensors,
 * DShot telemetry and battery meters, runs everything else as it always
 * does (its own gyro's interrupts still pace the loop), and answers with
 * its motor outputs.
 *
 * Built only with USE_HITL. Such a build has no motor outputs at all (a
 * virtual motor device: no timer, DMA or pin is set up for them, and no
 * DShot command or ESC passthrough reaches them), so it cannot fly a real
 * craft.
 *
 * With USE_HITL_FLIGHT as well, the build does either, never both. Powered
 * up it is ordinary Betaflight, its own sensors and motors, and takes
 * nothing from a simulator (its frames are refused). Asked to over USB while
 * disarmed (below), it restarts into hardware in the loop, for that one run:
 * the mode is settled before anything is set up and cannot change until the
 * next reset, of whatever kind, which is into flight again. All that follows
 * is about hardware in the loop.
 *
 * Until a simulator is heard (and when none has been for 100 ms)
 * the board reads its own sensors and arming is disabled (NOGYRO); if that
 * happens while armed, the board disarms. While the simulator holds
 * (paused) the board stays armed but cannot be armed, sees a craft that
 * stands still (no rates, the last accelerometer reading), and its PID's
 * I-term is held at nothing, so that the flight goes on when it does.
 *
 * Frames are little-endian. Fields may be added at the end of either
 * frame; a reader takes what it knows and leaves the rest. The reply is
 * kept within one full-speed USB packet (64 bytes with MSP's 9 of
 * framing). The request, version 2 (as version 1):
 *   u8  version (2)
 *   u8  flags: bit 0 hold (the simulator is paused: nothing moves; the
 *       board stays as it is, armed or not, and will not arm)
 *   u32 simulator time, us, wrapping (echoed; the board also keeps its
 *       own clock's offset from it)
 *   f32 gyro[3], deg/s: the craft's true rates about Betaflight's body
 *       axes, X forward, Y left, Z up (roll right, pitch nose down and yaw
 *       nose left positive)
 *   f32 gyro rate of change[3], deg/s/s: carries the gyro on between
 *       frames, from the frame's simulator time (up to 1.5 ms)
 *   f32 acc[3], g: specific force along the same axes (+1 on Z when level)
 *   u8  motor count n
 *   f32 rpm[n]: each motor's mechanical speed, as its DShot telemetry
 * then, optional:
 *   f32 battery voltage, V, and current, A (the board's meters read these)
 *   f32 vibration reference speed, rpm: a motor turning this fast shakes
 *       the craft by the coefficients below, in proportion to its speed
 *       squared
 *   f32 gyro vibration[6], deg/s: X from the cosine and the sine of the
 *       motors' turning, then Y, then Z
 *   f32 acc vibration[6], g: likewise
 *   f32 gyro noise, deg/s per root Hz, and acc noise, g per root Hz
 *       (white, added by the board at its own sample rates; with these the
 *       simulator sends its true rates and forces, the board shaking them;
 *       a reference speed of 0 if the simulator shakes them itself, for
 *       the fields after these)
 *   f32 air pressure, Pa: the barometer (the board's own is not read)
 *   the GPS, now and then (each report, or 10 to 20 times a second):
 *     i32 latitude, i32 longitude, degrees * 1e7
 *     i32 altitude above sea level, cm
 *     i16 velocity north, east, down, cm/s
 *     u16 ground speed, cm/s, and u16 course, degrees * 10
 *     u8  fix: 0 none (not passed on: Betaflight's GPS goes stale), 2 2D,
 *         3 3D
 *     u8  satellites in use
 *     u16 accuracy across and up, cm
 * The reply (version 2 packs the motors and channels; version 1 sent the
 * motors as floats and 8 channels of 16 bits):
 *   u8  version (2)
 *   u8  flags: bit 0 armed, bit 1 the simulator's data in use, bit 2 the
 *       request was refused (short, or not finite: nothing taken from it),
 *       bit 3 flip over after crash (turtle mode): the motors turn
 *       backwards (a DShot command, which the virtual motors cannot pass on)
 *   u32 the request's simulator time
 *   u32 board time, us
 *   u32 arming disable flags
 *   u8  motor count n
 *   u16 motor[n]: the mixer's outputs, as the motor protocol takes them,
 *       rounded (DShot: 0 stopped, 48 to 2047 running)
 *   u8  flight modes: bit 0 angle, bit 1 horizon (neither: acro)
 *   u8  channel count c (up to 16): the receiver's, as MSP_RC gives them
 *       (roll, pitch, yaw, throttle, then the AUX channels)
 *   u16 channel[min(c, 4)], us: the sticks
 *   u8  channel[c - 4]: the rest, (us - 1000) / 4, 0 to 250
 * A request of another version is answered by the version alone, but for
 * version 0, which changes nothing and is answered by the version and how
 * the board is set up:
 *   u8  1 if the motor protocol is DShot
 *   u8  motor count
 *   u8  1 if DShot telemetry (bidirectional DShot) is on
 *   u16 gyro sample rate, Hz
 *   u16 PID loop rate, Hz
 *   u8  motor poles
 *   u8  0 (older builds: 1 if yaw_motors_reversed is on, which they then
 *       followed in hardware in the loop too; this one does not)
 *   u8  0 a build for the simulator only, 1 one that flies, flying now, 2
 *       one that flies, in hardware in the loop now (older builds end
 *       before this)
 * Version 0 followed by the four letters HITL asks a build that flies to
 * restart into hardware in the loop. It is answered likewise, and does so if
 * it is flying now (1), disarmed, and asked over USB. After that it does not
 * arm to fly until its power has been cut (hitlOnDesk).
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "common/streambuf.h"
#include "drivers/motor_types.h"

#define HITL_VERSION 2
#define HITL_MAX_MOTORS 8U
#define HITL_GPS_BYTES 28
#define HITL_CHANNELS 16U
#define HITL_FULL_CHANNELS 4U

#define HITL_MODE_ANGLE   (1 << 0)
#define HITL_MODE_HORIZON (1 << 1)

#define HITL_REQUEST_HOLD (1 << 0)

#define HITL_FLAG_ARMED   (1 << 0)
#define HITL_FLAG_ACTIVE  (1 << 1)
#define HITL_FLAG_REFUSED (1 << 2)
#define HITL_FLAG_REVERSED (1 << 3)

#ifdef USE_HITL_FLIGHT
// Whether this run is hardware in the loop (otherwise the board flies), as
// settled by hitlBoot, once, before anything is set up.
bool hitlMode(void);
void hitlBoot(void);
// Set up to fly, but in the loop since it was last powered up, or spoken to
// by a simulator as if it were: it must not arm.
bool hitlOnDesk(void);
#else
static inline bool hitlMode(void) { return true; }
static inline void hitlBoot(void) {}
#endif
// Whether a simulator has been heard within the last 100 ms (holding or not).
bool hitlHeard(void);
// Whether one is heard and holding (paused).
bool hitlHeld(void);
// Whether one is heard and not holding: flying.
bool hitlActive(void);
// The simulated gyro now (deg/s), if heard: nothing while it holds.
bool hitlGyro(float rates[3]);
// The simulated accelerometer now (g), if heard.
bool hitlAcc(float acc[3]);
// The simulator's speed of a motor as DShot telemetry gives it (eRPM / 100),
// if heard and it sent one for that motor.
bool hitlErpm(unsigned motor, uint32_t *erpm);
// The simulated battery (V, A), if active and sent.
bool hitlBattery(float *voltage, float *current);
// The mixer's outputs, as they would have gone to the motors.
void hitlMotorsWritten(const float *values, unsigned count);
// The motor device of a hardware-in-the-loop build: virtual.
bool hitlMotorDevInit(motorDevice_t *device, unsigned motorCount);
// MSP2_POLOT_HITL. True if the board is to restart into hardware in the loop
// once the answer has gone (hitlRestart).
bool hitlProcessMsp(sbuf_t *src, sbuf_t *dst);
void hitlRestart(void);
