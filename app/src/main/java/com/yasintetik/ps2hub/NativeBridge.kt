package com.yasintetik.ps2hub

import android.view.Surface

object NativeBridge {
    init {
        System.loadLibrary("ps2core")
    }

    external fun loadBios(path: String): Boolean
    external fun loadGame(path: String): Boolean
    external fun updateSettings(scale: Int, fpsCap: Int, vulkan: Boolean, frameGen: Boolean)
    external fun sendInput(mask: Int, lx: Float, ly: Float)
    external fun initVulkan(surface: Surface?): Boolean
    external fun stepFrame(): String
    external fun getStatus(): String
}
