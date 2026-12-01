#include "mbed.h"

#include "../../protocol/ewok_protocol.h"
#include "../../protocol/ewok_safety.h"

#include <array>
#include <cstdint>
#include <cstring>

#ifndef EWOK_KL25_BOOT_EPOCH
#define EWOK_KL25_BOOT_EPOCH 0ULL
#endif

namespace {
constexpr uint32_t kServoPeriodUs = 20000;
constexpr uint32_t kSafetyPollMs = 10;

/* The KL25Z Mbed target has no mbed::Watchdog driver; its SIM COP is the
 * on-chip watchdog. With the 1 kHz LPO and COPT=3 the nominal timeout is
 * 8192 ticks (~8.2 s). This detects a main-loop hang; link timeout is separate. */
void watchdog_start() {
  SIM->COPC = SIM_COPC_COPCLKS_MASK | SIM_COPC_COPT(3);
}

void watchdog_kick() {
  SIM->SRVCOP = 0x55u;
  SIM->SRVCOP = 0xAAu;
}

/* These outputs are initialized with zero duty. No pulses are emitted unless a
 * future, separately reviewed calibration/session integration enables them. */
class SafeServoOutputs {
 public:
  SafeServoOutputs()
      : leg1_(PTE29), leg2_(PTE30), leg3_(PTE31), leg4_(PTD5), head_(PTE21) {
    configure(leg1_);
    configure(leg2_);
    configure(leg3_);
    configure(leg4_);
    configure(head_);
  }

  void disable() {
    leg1_.write(0.0f);
    leg2_.write(0.0f);
    leg3_.write(0.0f);
    leg4_.write(0.0f);
    head_.write(0.0f);
  }

 private:
  static void configure(PwmOut& output) {
    output.period_us(kServoPeriodUs);
    output.write(0.0f);
  }

  PwmOut leg1_;
  PwmOut leg2_;
  PwmOut leg3_;
  PwmOut leg4_;
  PwmOut head_;
};

UnbufferedSerial uart(PTE0, PTE1, 115200);
Timer uptime;
SafeServoOutputs servos;
ewok_parser_t parser;
ewok_safety_state_t safety{};
ewok_safety_config_t config{};

bool send_reply(const ewok_frame_t& request, const ewok_safety_result_t& result) {
  ewok_frame_t reply{};
  uint8_t wire[EWOK_MAX_FRAME_SIZE]{};
  size_t written = 0;
  bool made = false;
  if (result.nack != 0) {
    if (result.nack == EWOK_NACK_STALE_SESSION) {
      made = ewok_make_nack_for_session(&request, result.active_session_id,
                                        static_cast<uint8_t>(result.nack), &reply);
    } else {
      made = ewok_make_nack(&request, static_cast<uint8_t>(result.nack), &reply);
    }
  } else {
    made = ewok_make_ack(&request, &reply);
  }
  if (!made || !ewok_encode(&reply, wire, sizeof(wire), &written)) return false;
  uart.write(wire, written);
  return true;
}

void accept_frame(const ewok_frame_t& frame, uint32_t nowMs) {
  const ewok_safety_result_t result = ewok_safety_handle(&safety, &config, &frame, nowMs);
  switch (result.action) {
    case EWOK_ACTION_STOP_TRAJECTORY:
    case EWOK_ACTION_DISARM:
      servos.disable();
      break;
    case EWOK_ACTION_ARM:
    case EWOK_ACTION_SET_JOINTS:
    case EWOK_ACTION_MOVE:
    case EWOK_ACTION_SET_EXPRESSION:
    case EWOK_ACTION_NONE:
    default:
      /* Motion application remains locked until persistent calibration and a
       * durable, monotonic boot epoch are integrated for the target. */
      break;
  }
  (void)send_reply(frame, result);
}

void poll_uart(uint32_t nowMs) {
  while (uart.readable()) {
    uint8_t byte = 0;
    if (uart.read(&byte, 1) != 1) break;
    ewok_frame_t frame{};
    if (ewok_parser_feed(&parser, byte, &frame)) accept_frame(frame, nowMs);
  }
}
}  // namespace

int main() {
  ewok_parser_init(&parser);
  (void)ewok_safety_init(&safety, EWOK_KL25_BOOT_EPOCH);
  config.link_timeout_ms = EWOK_DEFAULT_LINK_TIMEOUT_MS;
  config.calibration_valid = false;  // no validated per-joint calibration exists
  for (size_t i = 0; i < EWOK_JOINT_COUNT; ++i) {
    config.min_cdeg[i] = 0;
    config.max_cdeg[i] = 0;
  }

  uptime.start();
  watchdog_start();

  for (;;) {
    const auto nowMs = static_cast<uint32_t>(uptime.read_ms());
    poll_uart(nowMs);
    (void)ewok_safety_tick(&safety, &config, nowMs);
    watchdog_kick();
    ThisThread::sleep_for(std::chrono::milliseconds(kSafetyPollMs));
  }
}
