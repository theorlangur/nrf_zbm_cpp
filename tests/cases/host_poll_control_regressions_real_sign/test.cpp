#include <cstdio>

// Match the signed values used by ZBOSS zb_errors.h. The default Poll Control
// stub retains positive values for its legacy fixtures; these overrides make
// this translation unit exercise the real-sign status-mapping path.
#define RET_INVALID_PARAMETER_1 -10
#define RET_INVALID_PARAMETER_2 -11
#define RET_INVALID_PARAMETER_3 -12
#define RET_INVALID_PARAMETER_4 -13
#define RET_INVALID_PARAMETER_6 -15

#include <nrfzbmcpp/zbm.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>

int main()
{
    int failures = 0;
    const zb_ret_t invalid_parameters[]{
        RET_INVALID_PARAMETER_1,
        RET_INVALID_PARAMETER_2,
        RET_INVALID_PARAMETER_3,
        RET_INVALID_PARAMETER_4,
        RET_INVALID_PARAMETER_6,
    };

    for (const auto status : invalid_parameters)
    {
        if (zbm::status_to_zcl_status(status) != ZB_ZCL_STATUS_INVALID_FIELD)
        {
            std::fprintf(stderr, "real-sign status mapping failed for %d\n", status);
            ++failures;
        }
    }

    if (zbm::status_to_zcl_status(RET_ERROR) != ZB_ZCL_STATUS_FAIL)
    {
        std::fprintf(stderr, "generic error status mapping failed\n");
        ++failures;
    }

    return failures == 0 ? 0 : 1;
}
