package com.yasintetik.ps2hub

import android.os.Bundle
import android.os.Environment
import android.widget.*
import androidx.appcompat.app.AppCompatActivity

class MainActivity : AppCompatActivity() {

    private var scale = 2
    private var fpsCap = 60
    private var vulkanEnabled = true
    private var frameGenEnabled = false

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
            setPadding(0, 12, 0, 16)
        }

        val btnScan = Button(this).apply { text = "Download icinde .iso / .bin Tara" }
        val listView = ListView(this).apply {
            layoutParams = LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                320
            )
        }

        val btnToggleScale = Button(this).apply { text = "Cozunurluk: ${scale}x" }
        val btnToggleFps = Button(this).apply { text = "FPS Limiti: $fpsCap" }
        val btnStep = Button(this).apply { text = "1 Frame Calistir (MIPS Step)" }
        val btnCross = Button(this).apply { text = "Sanal [X] Bas" }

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

        btnStep.setOnClickListener {
            statusText.text = NativeBridge.stepFrame()
        }

        btnCross.setOnClickListener {
            NativeBridge.sendInput(1, 0f, 0f)
            statusText.text = NativeBridge.stepFrame()
        }

        root.addView(title)
        root.addView(statusText)
        root.addView(btnScan)
        root.addView(listView)
        root.addView(btnToggleScale)
        root.addView(btnToggleFps)
        root.addView(btnStep)
        root.addView(btnCross)
        setContentView(root)
    }
}
