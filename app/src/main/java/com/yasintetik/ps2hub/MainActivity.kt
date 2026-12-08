package com.yasintetik.ps2hub

import android.os.Bundle
import android.os.Environment
import android.os.Handler
import android.os.Looper
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.widget.*
import androidx.appcompat.app.AppCompatActivity

class MainActivity : AppCompatActivity() {

    private var scale = 2
    private var fpsCap = 60
    private var vulkanEnabled = true
    private var frameGenEnabled = false
    private var activeMask = 0
    private var surfaceView: SurfaceView? = null
    private var surfaceReady = false
    private var runningLoop = false
    private val handler = Handler(Looper.getMainLooper())
    private var statusViewRef: TextView? = null

    private val loopRunnable = object : Runnable {
        override fun run() {
            if (!runningLoop) return
            statusViewRef?.let { renderFrameAndPresent(it) }
            val delayMs = (1000L / fpsCap.coerceIn(15, 120)).coerceAtLeast(8L)
            handler.postDelayed(this, delayMs)
        }
    }

    private fun renderFrameAndPresent(statusText: TextView) {
        val info = NativeBridge.stepFrame()
        val sv = surfaceView
        if (surfaceReady && sv != null && sv.holder.surface.isValid) {
            NativeBridge.presentSurface(sv.holder.surface)
        }
        statusText.text = info
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        NativeBridge.updateSettings(scale, fpsCap, vulkanEnabled, frameGenEnabled)
        NativeBridge.initVulkan(null)

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(36, 48, 36, 36)
        }

        val title = TextView(this).apply {
            text = "PS2Hub — Custom PS2 Emulator"
            textSize = 22f
        }
        val statusText = TextView(this).apply {
            text = NativeBridge.getStatus()
            setPadding(0, 12, 0, 12)
        }
        statusViewRef = statusText

        val sv = SurfaceView(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                320
            )
        }
        sv.holder.addCallback(object : SurfaceHolder.Callback {
            override fun surfaceCreated(holder: SurfaceHolder) {
                surfaceReady = true
                NativeBridge.initVulkan(holder.surface)
                NativeBridge.presentSurface(holder.surface)
            }

            override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
                surfaceReady = holder.surface.isValid
            }

            override fun surfaceDestroyed(holder: SurfaceHolder) {
                surfaceReady = false
                runningLoop = false
                handler.removeCallbacks(loopRunnable)
            }
        })
        surfaceView = sv

        val btnScan = Button(this).apply { text = "Download icinde .iso / .bin Tara" }
        val listView = ListView(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                220
            )
        }

        val btnToggleScale = Button(this).apply { text = "Cozunurluk: ${scale}x" }
        val btnToggleFps = Button(this).apply { text = "FPS Limiti: $fpsCap" }
        val btnStep = Button(this).apply { text = "1 Frame Calistir" }
        val btnToggleLoop = Button(this).apply { text = "Surekli Dongu: Kapali" }

        val padRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
        }
        val btnUp = Button(this).apply { text = "UP" }
        val btnDown = Button(this).apply { text = "DN" }
        val btnCross = Button(this).apply { text = "[X]" }
        val btnCircle = Button(this).apply { text = "[O]" }
        padRow.addView(btnUp)
        padRow.addView(btnDown)
        padRow.addView(btnCross)
        padRow.addView(btnCircle)

        btnScan.setOnClickListener {
            val dlDir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS)
            val files = dlDir?.listFiles { f ->
                val n = f.name.lowercase()
                n.endsWith(".iso") || n.endsWith(".bin") || n.endsWith(".elf")
            }?.map { it.absolutePath } ?: emptyList()

            listView.adapter = ArrayAdapter(this, android.R.layout.simple_list_item_1, files)
            statusText.text = "Bulunan dosya: ${files.size}"
        }

        listView.setOnItemClickListener { _, _, pos, _ ->
            val path = listView.adapter.getItem(pos) as String
            if (path.lowercase().endsWith(".bin")) {
                NativeBridge.loadBios(path)
            } else {
                NativeBridge.loadGame(path)
            }
            statusText.text = NativeBridge.getStatus()
        }

        btnToggleScale.setOnClickListener {
            scale = if (scale >= 3) 1 else scale + 1
            btnToggleScale.text = "Cozunurluk: ${scale}x"
            NativeBridge.updateSettings(scale, fpsCap, vulkanEnabled, frameGenEnabled)
            statusText.text = NativeBridge.getStatus()
        }

        btnToggleFps.setOnClickListener {
            fpsCap = when (fpsCap) {
                30 -> 60
                60 -> 120
                else -> 30
            }
            btnToggleFps.text = "FPS Limiti: $fpsCap"
            NativeBridge.updateSettings(scale, fpsCap, vulkanEnabled, frameGenEnabled)
        }

        btnUp.setOnClickListener {
            activeMask = activeMask xor 1
            NativeBridge.sendInput(activeMask, 0f, 1f)
            renderFrameAndPresent(statusText)
        }
        btnDown.setOnClickListener {
            activeMask = activeMask xor 2
            NativeBridge.sendInput(activeMask, 0f, -1f)
            renderFrameAndPresent(statusText)
        }
        btnCross.setOnClickListener {
            activeMask = activeMask xor 4
            NativeBridge.sendInput(activeMask, 0f, 0f)
            renderFrameAndPresent(statusText)
        }
        btnCircle.setOnClickListener {
            activeMask = activeMask xor 8
            NativeBridge.sendInput(activeMask, 0f, 0f)
            renderFrameAndPresent(statusText)
        }

        btnStep.setOnClickListener {
            renderFrameAndPresent(statusText)
        }

        btnToggleLoop.setOnClickListener {
            runningLoop = !runningLoop
            btnToggleLoop.text = if (runningLoop) "Surekli Dongu: Acik" else "Surekli Dongu: Kapali"
            handler.removeCallbacks(loopRunnable)
            if (runningLoop) {
                handler.post(loopRunnable)
            }
        }

        root.addView(title)
        root.addView(statusText)
        root.addView(sv)
        root.addView(btnScan)
        root.addView(listView)
        root.addView(btnToggleScale)
        root.addView(btnToggleFps)
        root.addView(padRow)
        root.addView(btnStep)
        root.addView(btnToggleLoop)
        setContentView(root)
    }

    override fun onPause() {
        super.onPause()
        runningLoop = false
        handler.removeCallbacks(loopRunnable)
    }
}
