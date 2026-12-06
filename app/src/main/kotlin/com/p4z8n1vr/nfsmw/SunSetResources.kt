package com.p4z8n1vr.nfsmw

import java.io.File
import java.io.IOException
import java.util.Locale
import java.util.function.Consumer

/** Archive-local resources for a future native SunSet renderer. Never loads Windows plugins. */
internal object SunSetResources {
    private val dataFiles = listOf("Config.yml", "Weather.yml", "SpotLights.yml", "Flares.yml",
        "Meshes.yml", "Textures.yml", "volume.dds")
    private val shaders = listOf("CAR", "GLOSSYWINDOW", "PARTICLES", "SCREENFILTER", "SKYBOX", "TREE",
        "WORLDNOFOG", "WORLDNORMALMAPNOFOG", "WORLDNORMALMAP", "WORLDPRELIT", "WORLDREFLECT", "WORLD")
        .map { "IDI_${it}_FX" }
    private val dataKeys = dataFiles.map { it.lowercase(Locale.ROOT) }.toSet()
    private val shaderKeys = shaders.map { it.lowercase(Locale.ROOT) }.toSet()
    private const val MAX_RESOURCE = 2L * 1024 * 1024

    private fun key(path: String): String? {
        val s = path.replace('\\', '/')
        if (s.startsWith('/') || ':' in s || '\u0000' in s) return null
        val parts = s.split('/').filter { it.isNotEmpty() && it != "." }
        if (parts.any { it == ".." }) return null
        return parts.joinToString("/").lowercase(Locale.ROOT)
    }
    private fun join(root: String, relative: String) = if (root.isEmpty()) relative else "$root/$relative"

    fun wanted(path: String): Boolean {
        val p = key(path) ?: return false
        val leaf = p.substringAfterLast('/')
        val parent = p.substringBeforeLast('/', "")
        return ((parent == "scripts/sunsetdata" || parent.endsWith("/scripts/sunsetdata")) && leaf in dataKeys) ||
            ((parent == "shaders" || parent.endsWith("/shaders")) && leaf in shaderKeys)
    }

    fun checkSize(path: String, size: Long) {
        if (wanted(path) && size > MAX_RESOURCE) throw IOException("SunSet: resource too large: $path")
    }

    /** A complete SunSet pack gets its original data stored beside its mapped replacements.
     * A texture-only archive is still a texture-only install. The hidden subdirectory is not
     * a replacement pack and is removed automatically with its parent pack.
     */
    fun stage(files: Map<String, File>, meta: String, work: File, log: Consumer<String>): File? {
        val metaKey = key(meta) ?: return null
        val suffix = "texturepacks/sunset/meta.json"
        if (metaKey != suffix && !metaKey.endsWith("/$suffix")) return null
        val gameRoot = metaKey.removeSuffix(suffix).trimEnd('/')
        val lookup = HashMap<String, File>()
        for ((name, file) in files) {
            val p = key(name) ?: continue
            if (wanted(name) || p.substringAfterLast('/') == "exhaust.nfsms") {
                if (lookup.put(p, file) != null) throw IOException("SunSet: duplicate resource $name")
            }
        }
        val dataRoot = join(gameRoot, "scripts/sunsetdata")
        val shaderRoot = join(gameRoot, "shaders")
        if (lookup.keys.none { it.startsWith("$dataRoot/") || it.startsWith("$shaderRoot/") }) return null
        val root = File(work, ".sunset")
        val raw = File(root, "textures")
        if (!raw.mkdirs()) throw IOException("SunSet: cannot create resource directory")
        fun copy(source: File, dest: File) {
            if (source.length() !in 1..MAX_RESOURCE) throw IOException("SunSet: invalid resource ${dest.name}")
            if (!dest.parentFile!!.isDirectory && !dest.parentFile!!.mkdirs())
                throw IOException("SunSet: cannot create ${dest.parentFile}")
            source.copyTo(dest, overwrite = false)
        }
        for (name in dataFiles) {
            val source = lookup[join(dataRoot, name.lowercase(Locale.ROOT))]
                ?: throw IOException("SunSet: missing $name")
            if (name == "volume.dds") {
                val head = ByteArray(4)
                if (source.inputStream().use { it.read(head) } != 4 || !head.contentEquals(byteArrayOf(68,68,83,32)))
                    throw IOException("SunSet: invalid volume DDS")
            }
            copy(source, File(root, "data/$name"))
        }
        for (name in shaders) {
            val source = lookup[join(shaderRoot, name.lowercase(Locale.ROOT))]
                ?: throw IOException("SunSet: missing shader $name")
            copy(source, File(root, "shaders/$name"))
        }
        // The supplied distribution places this optional PC script beside the game-root folder.
        val outer = gameRoot.substringBeforeLast('/', "")
        val exhaust = lookup[join(gameRoot, "exhaust.nfsms")] ?: lookup[join(outer, "exhaust.nfsms")]
        if (exhaust != null) copy(exhaust, File(root, "scripts/exhaust.nfsms"))
        log.accept("pack SunSet: staged original data and shader resources (rendering not enabled)")
        return raw
    }
}
