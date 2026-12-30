#include "Renderer/ImageComparison.h"

#include <gtest/gtest.h>

#include <initializer_list>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // Two pixels beside each other.
        ImageData CreateImage(std::initializer_list<int> bytes)
        {
            ImageData image{.width = 2, .height = 1};
            for (const int byte : bytes)
                image.pixels.push_back(static_cast<std::byte>(byte));

            return image;
        }
    }

    TEST(ImageComparisonTests, SameImagesHaveNoDifference)
    {
        const ImageData image = CreateImage({10, 20, 30, 255, 40, 50, 60, 255});

        const auto difference = CompareImages(image, image);

        ASSERT_TRUE(difference.has_value());
        EXPECT_EQ(difference->largest, 0);
        EXPECT_EQ(difference->average, 0.0);
        EXPECT_EQ(difference->changedPixelCount, 0u);
        EXPECT_EQ(difference->picture, CreateImage({0, 0, 0, 255, 0, 0, 0, 255}));
    }

    TEST(ImageComparisonTests, DifferenceIsFoundInBothDirections)
    {
        const ImageData first = CreateImage({10, 20, 30, 255, 40, 50, 60, 255});
        const ImageData second = CreateImage({12, 20, 30, 255, 40, 10, 60, 0});

        const auto difference = CompareImages(first, second);

        ASSERT_TRUE(difference.has_value());
        EXPECT_EQ(difference->largest, 40);
        EXPECT_DOUBLE_EQ(difference->average, 7.0);
        EXPECT_EQ(difference->changedPixelCount, 2u);
        EXPECT_EQ(difference->visiblePixelCount, 1u);
        EXPECT_EQ(difference->picture, CreateImage({16, 0, 0, 255, 0, 255, 0, 255}));
    }

    TEST(ImageComparisonTests, SizesMustBeTheSame)
    {
        const ImageData wide = CreateImage({0, 0, 0, 255, 0, 0, 0, 255});
        const ImageData high{.width = 1, .height = 2, .pixels = wide.pixels};

        EXPECT_FALSE(CompareImages(wide, high).has_value());
    }
}
