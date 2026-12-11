/* Compile the same portable C implementation used by host tests and KL25. */
extern "C" {
#include "../../control/ewok_control.c"
#include "../../control/ewok_runtime.c"
#include "../../control/ewok_expression.c"
#include "../../security/ewok_auth.c"
}
