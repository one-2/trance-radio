// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.annotation.SuppressLint
import android.content.ActivityNotFoundException
import android.content.Intent
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Rect
import android.net.Uri
import android.view.View
import android.view.Gravity
import android.view.ViewGroup
import android.widget.Button
import android.widget.TextView
import java.nio.ByteBuffer
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/**
 * The car head unit with the monkey on top. The picture comes from src/face/ (the web page's too); the
 * buttons over its keys and knob are the only input.
 */
@SuppressLint("ViewConstructor")
class RadioView(context: Context, private val onButton: (Int) -> Unit) : ViewGroup(context) {
    private val monkey = MonkeyView(context).apply { contentDescription = context.getString(R.string.monkey) }
    private val unit = UnitView(context)
    private val buttons = List(BUTTONS) { i ->
        Button(context).apply {
            background = null
            stateListAnimator = null
            setOnClickListener { onButton(i) }
        }
    }
    // Shown only when above 0, so that an underrun can be told from another cause of a click.
    private val late = TextView(context).apply {
        gravity = Gravity.CENTER
        textSize = 11f
        setTextColor(0xFF9999AA.toInt())
    }
    private var shownUnderruns = 0
    // Under the unit: the originals of the station tuned. Opens the browser.
    private val originals = TextView(context).apply {
        gravity = Gravity.CENTER
        textSize = 12f
        setTextColor(0xFF99CCFF.toInt())
        setOnClickListener { open() }
    }
    private val links = Native.links()
    private var geometry = Native.faceLayout(false)
    private var wide = false

    init {
        addView(unit)
        addView(monkey)
        buttons.forEach { addView(it) }
        addView(late)
        addView(originals)
        describe()
    }

    /** The buttons' spoken names, and the monkey's clap. Call after a change of Player. */
    fun describe() {
        val stations = Native.stations()
        val names = listOf(
            context.getString(R.string.previous),
            context.getString(if (Player.playing) R.string.stop else R.string.play),
            context.getString(R.string.next),
            context.getString(R.string.display),
            context.getString(R.string.band),
        ) + List(PRESETS) { i ->
            val at = Player.bank * PRESETS + i
            if (at < stations.size) context.getString(R.string.station, at + 1, stations[at])
            else context.getString(R.string.no_station)
        }
        buttons.forEachIndexed { i, b ->
            b.contentDescription = names[i]
            b.isEnabled = i < PRESET || Player.bank * PRESETS + i - PRESET < stations.size
        }
        val at = Player.station
        val linked = links[2 * at].isNotEmpty()
        originals.text =
            if (linked) links[2 * at + 1] else context.getString(R.string.no_originals, stations[at])
        originals.isClickable = linked
        originals.paint.isUnderlineText = linked
        monkey.invalidate()
    }

    private fun open() {
        val link = links[2 * Player.station]
        if (link.isEmpty()) return
        try {
            context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(link)))
        } catch (e: ActivityNotFoundException) {
            originals.text = link   // no browser: the address can be read
        }
    }

    override fun onMeasure(widthSpec: Int, heightSpec: Int) {
        setMeasuredDimension(MeasureSpec.getSize(widthSpec), MeasureSpec.getSize(heightSpec))
    }

    override fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {
        val across = r - l
        val down = b - t
        if (across <= 0 || down <= 0) return
        wide = across > down
        geometry = Native.faceLayout(wide)
        val width = geometry[0]
        val height = geometry[1]
        val size = if (wide) 200f else 180f
        // The largest unit that fits with the monkey; the buttons (52 pixels) stay 48 dp where they can.
        val least = 48f / 52f * resources.displayMetrics.density
        // The link's height, and the underrun line under it.
        val link = (48 * resources.displayMetrics.density).roundToInt()
        val line = (18 * resources.displayMetrics.scaledDensity).roundToInt()
        val room = down - link - line
        var scale = min(across / width.toFloat(), room / (height + size * FEET))
        scale = max(scale, min(least, across / width.toFloat()))
        val side = max(0f, min(size * scale, (room - height * scale) / FEET))
        val w = (width * scale).roundToInt()
        val h = (height * scale).roundToInt()
        val left = (across - w) / 2
        val top = (side * FEET).roundToInt() + max(0, (room - h - (side * FEET).roundToInt()) / 2)

        place(unit, left, top, w, h)
        place(originals, 0, top + h, across, link)
        place(late, 0, down - line, across, line)
        val m = side.roundToInt()
        place(monkey, (across - m) / 2, top - (side * FEET).roundToInt(), m, m)
        buttons.forEachIndexed { i, button ->
            val at = 2 + 4 * i
            place(
                button, left + (geometry[at] * scale).roundToInt(), top + (geometry[at + 1] * scale).roundToInt(),
                (geometry[at + 2] * scale).roundToInt(), (geometry[at + 3] * scale).roundToInt(),
            )
        }
    }

    private fun place(view: View, x: Int, y: Int, w: Int, h: Int) {
        view.measure(MeasureSpec.makeMeasureSpec(w, MeasureSpec.EXACTLY), MeasureSpec.makeMeasureSpec(h, MeasureSpec.EXACTLY))
        view.layout(x, y, x + w, y + h)
    }

    /** The picture, drawn anew for every frame while it is on the screen: a long station name scrolls also when stopped. */
    private inner class UnitView(context: Context) : View(context) {
        private var bitmap: Bitmap? = null
        private var pixels: ByteBuffer? = null
        private val paint = Paint().apply { isFilterBitmap = false }
        private val to = Rect()

        override fun onDraw(canvas: Canvas) {
            val w = geometry[0]
            val h = geometry[1]
            if (bitmap?.width != w || bitmap?.height != h) {
                bitmap = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
                pixels = ByteBuffer.allocateDirect(w * h * 4)
            }
            val buffer = pixels!!
            var held = 0
            buttons.forEachIndexed { i, b -> if (b.isPressed) held = held or (1 shl i) }
            val heard = Player.heard
            Native.faceDraw(
                buffer, if (Player.playing && heard != null) heard.now() else -1L, Player.playing,
                Player.station, Player.bank, Player.mode, held, System.nanoTime() / 1e9, wide,
            )
            buffer.rewind()
            bitmap!!.copyPixelsFromBuffer(buffer)
            to.set(0, 0, width, height)
            canvas.drawBitmap(bitmap!!, null, to, paint)
            val underruns = Player.underruns
            if (underruns != shownUnderruns) {
                shownUnderruns = underruns
                late.post { late.text = if (underruns > 0) context.getString(R.string.underruns, underruns) else "" }
            }
            postInvalidateOnAnimation()
        }
    }

    companion object {
        /** face::Button's order. */
        const val PREVIOUS = 0
        const val PLAY = 1
        const val NEXT = 2
        const val DISPLAY = 3
        const val BAND = 4
        const val PRESET = 5
        const val PRESETS = 6
        private const val BUTTONS = PRESET + PRESETS

        /** art/monkey.svg: the soles, from the top of the drawing. */
        private const val FEET = 496.5f / 512f
    }
}
