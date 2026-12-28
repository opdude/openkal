/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "openkal/client/ClickMarker.h"

#include "openkal/platform/Log.h"
#include "openkal/platform/Path.h"
#include "openkal/terrain/GtxLoader.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace openkal::client {
    namespace {

        constexpr float kRadius = 9.0f;
        constexpr float kLift = 0.45f;
        constexpr int kFrames = 15;
        constexpr float kDrawSeconds = 0.5f;

        engine::MeshHandle create_quad(engine::IEngine& engine, float u1) {
            const engine::VertexP3T2 verts[4] = {
                {-kRadius, kLift, -kRadius, 0.0f, 0.0f},
                {kRadius, kLift, -kRadius, u1, 0.0f},
                {kRadius, kLift, kRadius, u1, 1.0f},
                {-kRadius, kLift, kRadius, 0.0f, 1.0f},
            };
            const std::uint32_t idx[6] = {0, 1, 2, 0, 2, 3};
            return engine.create_mesh(verts, 4, idx, 6);
        }

        engine::TextureHandle
        load(engine::IEngine& engine, const std::string& data_root, const char* name) {
            const std::string path =
                platform::join_path(platform::join_path(data_root, "Effect/Tex"), name);
            terrain::ImageRgba image;
            if (terrain::load_tga_rgba(path, image) && !image.rgba.empty()) {
                return engine.create_texture_rgba8(
                    image.rgba.data(), image.width, image.height, true);
            }
            log::warn("ClickMarker: missing " + path);
            const std::uint8_t px[4] = {120, 110, 60, 255};
            return engine.create_texture_rgba8(px, 1, 1, true);
        }

    }  // namespace

    bool ClickMarker::init(engine::IEngine& engine, const std::string& data_root) {
        destroy(engine);
        m_frame_quad = create_quad(engine, 1.0f / kFrames);
        m_glow_quad = create_quad(engine, 1.0f);
        m_frames = load(engine, data_root, "move_circle.tga");
        m_glow = load(engine, data_root, "move_glow.tga");
        return static_cast<bool>(m_frame_quad) && static_cast<bool>(m_glow_quad) &&
               static_cast<bool>(m_frames) && static_cast<bool>(m_glow);
    }

    void ClickMarker::destroy(engine::IEngine& engine) {
        for (auto* mesh : {&m_frame_quad, &m_glow_quad}) {
            if (*mesh) {
                engine.destroy_mesh(*mesh);
                *mesh = {};
            }
        }
        for (auto* texture : {&m_frames, &m_glow}) {
            if (*texture) {
                engine.destroy_texture(*texture);
                *texture = {};
            }
        }
        m_life = 0.0f;
    }

    void ClickMarker::show(float wx, float wy, float wz) {
        const float dx = wx - m_x;
        const float dz = wz - m_z;
        const bool moved = (dx * dx + dz * dz) > 0.25f;
        const bool was_hidden = m_life <= 0.0f;
        m_x = wx;
        m_y = wy;
        m_z = wz;
        m_life = 8.0f;  // Refreshed while walking; fades if stuck.
        if (was_hidden || moved) {
            m_age = 0.0f;
        }
    }

    void ClickMarker::clear() {
        m_life = 0.0f;
    }

    void ClickMarker::tick(float dt) {
        if (m_life <= 0.0f) {
            return;
        }
        m_age += dt;
        m_life = std::max(0.0f, m_life - dt);
    }

    void ClickMarker::draw(engine::IEngine& engine) const {
        if (m_life <= 0.0f || !m_frame_quad || !m_glow_quad) {
            return;
        }
        const auto model = engine::Mat4::translation(m_x, m_y, m_z);
        const auto submit =
            [&](engine::MeshHandle mesh, engine::TextureHandle texture, float u, float strength) {
                engine.draw_mesh_textured(mesh,
                                          texture,
                                          model,
                                          /*alpha_blend=*/false,
                                          /*two_sided=*/true,
                                          /*alpha_test=*/false,
                                          /*additive=*/true,
                                          u,
                                          0.0f,
                                          strength,
                                          strength,
                                          strength,
                                          1.0f);
            };
        const int frame = std::min(kFrames - 1, static_cast<int>(m_age / kDrawSeconds * kFrames));
        engine.set_polygon_offset(-4.0f, -64.0f);
        submit(m_frame_quad, m_frames, static_cast<float>(frame) / kFrames, 1.0f);
        if (m_age > kDrawSeconds) {
            // The finished sign glows and dims until the character arrives.
            submit(
                m_glow_quad, m_glow, 0.0f, 0.5f - 0.5f * std::cos((m_age - kDrawSeconds) * 5.0f));
        }
        engine.set_polygon_offset(0.0f, 0.0f);
    }

}  // namespace openkal::client
