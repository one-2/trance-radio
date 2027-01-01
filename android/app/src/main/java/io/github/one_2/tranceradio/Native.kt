// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

/** The radio core (src/main/cpp/jni.cpp). */
object Native {
    /** Frames in one render() call (app::CHUNK). */
    const val CHUNK = 1024
    const val RATE = 48000

    init {
        System.loadLibrary("tranceradio")
    }

    external fun stations(): Array<String>

    /** For each station in order: where its originals are, and what the link says. "" = none. */
    external fun links(): Array<String>
    external fun create(seed: Long, station: Int, since: Double, cache: String): Long
    external fun render(session: Long, out: FloatArray)
    external fun destroy(session: Long)

    /** Width, height, then x, y, w, h of each button of the head unit (face::Button's order). */
    external fun faceLayout(wide: Boolean): IntArray

    /** The head unit's pixels for the frame `heard` (-1: nothing plays), into a direct buffer. */
    external fun faceDraw(
        buffer: java.nio.ByteBuffer, heard: Long, playing: Boolean, station: Int, bank: Int, mode: Int,
        pressed: Int, seconds: Double, wide: Boolean,
    )

    /** How far apart the cymbals are at this frame: 0 = they meet, 1 = open. */
    external fun opening(heard: Long): Float
}
