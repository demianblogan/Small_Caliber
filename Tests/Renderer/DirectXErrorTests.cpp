#include "Renderer/DirectXError.h"

#include <dxgi.h>
#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    TEST(DirectXErrorTests, FailureNamesTheCallAndTheCode)
    {
        EXPECT_EQ(DescribeFailure("CreateFence", E_INVALIDARG), "CreateFence failed with 0x80070057");
    }

    TEST(DirectXErrorTests, SuccessfulResultIsNotAnError)
    {
        EXPECT_TRUE(CheckResult("Present", S_OK).has_value());
        // A positive number is a success with a note, here "the window cannot be seen".
        EXPECT_TRUE(CheckResult("Present", DXGI_STATUS_OCCLUDED).has_value());
    }

    TEST(DirectXErrorTests, FailedResultBecomesItsDescription)
    {
        const auto result = CheckResult("Present", DXGI_ERROR_DEVICE_REMOVED);

        ASSERT_FALSE(result.has_value());
        EXPECT_EQ(result.error(), "Present failed with 0x887A0005");
    }

    TEST(DirectXErrorTests, RemovalReasonsDiffer)
    {
        EXPECT_NE(DescribeDeviceRemoval(DXGI_ERROR_DEVICE_HUNG), DescribeDeviceRemoval(DXGI_ERROR_DEVICE_REMOVED));
        EXPECT_EQ(DescribeDeviceRemoval(E_FAIL), "the reason is unknown");
    }
}
