// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.view.View
import kotlin.math.roundToInt

/**
 * art/monkey.svg as three drawables, pixel art on a 72 x 72 grid. Each is drawn once at that size and then
 * scaled up without smoothing, so no seams show between its pixels. The arms move as the drawing's head says.
 */
class MonkeyView(context: Context) : View(context) {
    private val body = pixels(R.drawable.monkey_body)
    private val armLeft = pixels(R.drawable.monkey_arm_left)
    private val armRight = pixels(R.drawable.monkey_arm_right)
    private val paint = Paint().apply { isFilterBitmap = false }
    private val to = RectF()

    private fun pixels(id: Int): Bitmap {
        val bitmap = Bitmap.createBitmap(GRID, GRID, Bitmap.Config.ARGB_8888)
        val drawable = context.getDrawable(id)!!
        drawable.setBounds(0, 0, GRID, GRID)
        drawable.draw(Canvas(bitmap))
        return bitmap
    }

    override fun onDraw(canvas: Canvas) {
        val side = minOf(width, height)
        if (side <= 0) return
        val heard = Player.heard
        val playing = Player.playing
        val opening = if (playing && heard != null) Native.opening(heard.now()) else 1f

        canvas.translate((width - side) / 2f, (height - side) / 2f)
        val unit = side / GRID.toFloat()
        val out = (9f * opening).roundToInt() * unit
        val up = (2f * opening).roundToInt() * unit
        to.set(0f, 0f, side.toFloat(), side.toFloat())
        canvas.drawBitmap(body, null, to, paint)
        to.offset(-out, -up)
        canvas.drawBitmap(armLeft, null, to, paint)
        to.offset(2 * out, 0f)
        canvas.drawBitmap(armRight, null, to, paint)

        if (playing) postInvalidateOnAnimation()
    }

    private companion object {
        const val GRID = 72
    }
}
