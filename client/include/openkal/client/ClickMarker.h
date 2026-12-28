/*
 * OpenKal - an open source KalOnline client and server.
 * Copyright (C) 2026 OpenKal contributors
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "openkal/engine/engine.h"

#include <string>

namespace openkal::client {

    /**
     * Click-to-move destination cue: the yin-yang sign from Effect/Tex, drawn stroke by
     * stroke on the ground and then left glowing until the character arrives.
     */
    class ClickMarker {
      public:
        /**
         * Builds the ground quads and loads the sign, releasing any earlier GPU objects.
         * @param engine Engine used to create the meshes and textures.
         * @param data_root Game data folder holding Effect/Tex.
         * @return True when every GPU object was created.
         */
        [[nodiscard]] bool init(engine::IEngine& engine, const std::string& data_root);

        /**
         * Releases GPU objects and hides the marker.
         * @param engine Engine owning the handles.
         */
        void destroy(engine::IEngine& engine);

        /**
         * Places the marker and refreshes its lifetime.
         *
         * The animation keeps running while the same destination is refreshed each frame;
         * it restarts only when the marker was hidden or the XZ target moved.
         * @param wx World X.
         * @param wy World Y (ground height at the destination).
         * @param wz World Z.
         */
        void show(float wx, float wy, float wz);

        /** Hides the marker immediately. */
        void clear();

        /**
         * Ages the marker and fades it out once its lifetime expires.
         * @param dt Frame delta in seconds.
         */
        void tick(float dt);

        /** @return True while the marker is still visible. */
        [[nodiscard]] bool active() const {
            return m_life > 0.0f;
        }

        /**
         * Draws the sign at the destination.
         * @param engine Engine used to submit the draws.
         */
        void draw(engine::IEngine& engine) const;

      private:
        /** Ground quad covering one animation frame. */
        engine::MeshHandle m_frame_quad{};

        /** Ground quad covering a whole texture. */
        engine::MeshHandle m_glow_quad{};

        /** Fifteen side-by-side frames of the sign being drawn. */
        engine::TextureHandle m_frames{};

        /** Finished sign with its glow. */
        engine::TextureHandle m_glow{};

        /** World X of the destination. */
        float m_x = 0.0f;

        /** World Y of the destination. */
        float m_y = 0.0f;

        /** World Z of the destination. */
        float m_z = 0.0f;

        /** Remaining lifetime in seconds; 0 hides the marker. */
        float m_life = 0.0f;

        /** Seconds since the marker was last shown, driving the animation. */
        float m_age = 0.0f;
    };

}  // namespace openkal::client
