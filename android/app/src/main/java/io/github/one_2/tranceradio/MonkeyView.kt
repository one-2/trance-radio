// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.one_2.tranceradio

import android.content.Context
import android.graphics.Canvas
import android.view.View

/** art/monkey.svg as three drawables. The arms turn about the points that the drawing's head names. */
class MonkeyView(context: Context) : View(context) {
    private val body = context.getDrawable(R.drawable.monkey_body)!!
    private val armLeft = context.getDrawable(R.drawable.monkey_arm_left)!!
    private val armRight = context.getDrawable(R.drawable.monkey_arm_right)!!

    override fun onDraw(canvas: Canvas) {
        val side = minOf(width, height)
        if (side <= 0) return
        val heard = Player.heard
        val playing = Player.playing
        val opening = if (playing && heard != null) Native.opening(heard.now()) else 1f

        canvas.translate((width - side) / 2f, (height - side) / 2f)
        val unit = side / 512f
        for (d in listOf(body, armLeft, armRight)) d.setBounds(0, 0, side, side)
        body.draw(canvas)
        canvas.save()
        canvas.rotate(-32f * opening, 150f * unit, 372f * unit)
        armLeft.draw(canvas)
        canvas.restore()
        canvas.save()
        canvas.rotate(32f * opening, 362f * unit, 372f * unit)
        armRight.draw(canvas)
        canvas.restore()

        if (playing) postInvalidateOnAnimation()
    }
}
