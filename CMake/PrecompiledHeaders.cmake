# Headers of the libraries that most of our files include. The compiler reads them once for a target and not anew for every
# file, which takes most of the time of a build.
#
# Only headers that never change belong here: after a change in one of them the whole target is compiled again. So none of our
# own, and <Windows.h> stays out, too, because its macros would reach every file.
#
# Every file still includes what it uses. Whether one has forgotten something is not noticed here, so CI builds without
# precompiled headers (CMAKE_DISABLE_PRECOMPILE_HEADERS).

function(small_caliber_precompile_headers target)
    target_precompile_headers(${target} PRIVATE
        <entt/entity/registry.hpp>
        <glm/common.hpp>
        <glm/ext/matrix_transform.hpp>
        <glm/geometric.hpp>
        <glm/gtc/quaternion.hpp>
        <glm/mat4x4.hpp>
        <glm/trigonometric.hpp>
        <glm/vec2.hpp>
        <glm/vec3.hpp>
        <glm/vec4.hpp>

        <algorithm>
        <array>
        <chrono>
        <cmath>
        <cstddef>
        <cstdint>
        <expected>
        <filesystem>
        <format>
        <functional>
        <memory>
        <optional>
        <ranges>
        <span>
        <string>
        <string_view>
        <utility>
        <vector>

        ${ARGN} # What only this target needs
    )
endfunction()
