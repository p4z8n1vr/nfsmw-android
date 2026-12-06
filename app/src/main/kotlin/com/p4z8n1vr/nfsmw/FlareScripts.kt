package com.p4z8n1vr.nfsmw

import java.io.File
import java.io.IOException
import java.nio.file.AtomicMoveNotSupportedException
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.util.Locale

/** One optional visual profile, applied to the original Xbox attribute database. */
internal object FlareScripts {
    const val ID = ":flare-profile"
    private const val MAX_BYTES = 65536L
    private const val MAX_LINES = 512
    private val identifier = Regex("[A-Za-z0-9_]{1,80}")
    private val fields = setOf(
        "flare_texture", "MinScale", "Maxscale", "MaxScale", "MinSize", "MaxSize", "Power", "ZBias"
    )
    data class Update(val node: String, val field: String, val value: String)

    private fun read(file: File): ByteArray {
        if (file.length() !in 1L..MAX_BYTES) throw IOException("Invalid flare script size")
        val bytes = file.readBytes()
        if (bytes.size.toLong() !in 1L..MAX_BYTES) throw IOException("Invalid flare script size")
        return bytes
    }

    fun parse(bytes: ByteArray): List<Update> {
        if (bytes.size.toLong() !in 1L..MAX_BYTES) throw IOException("Invalid flare script size")
        val out = ArrayList<Update>()
        for ((index, line) in bytes.toString(Charsets.UTF_8).removePrefix("\uFEFF").lineSequence().withIndex()) {
            val t = line.trim()
            if (t.isEmpty() || t.startsWith("#") || t.startsWith("//")) continue
            val w = t.split(Regex("\\s+"))
            if (w.size != 5 || w[0] != "update_field" || w[1] != "light_flares_cg" ||
                !identifier.matches(w[2]) || w[3] !in fields) {
                throw IOException("Unsupported flare command at line ${index + 1}")
            }
            val value = w[4].toFloatOrNull()
            if (value == null || !value.isFinite()) throw IOException("Invalid flare value at line ${index + 1}")
            if (w[3] == "flare_texture" && (w[4].toIntOrNull() ?: -1) !in 0..2) {
                throw IOException("Invalid flare texture index at line ${index + 1}")
            }
            out.add(Update(w[2], w[3], w[4]))
            if (out.size > MAX_LINES) throw IOException("Too many flare updates")
        }
        if (out.isEmpty()) throw IOException("No flare updates")
        return out
    }

    /** Detects flare install scripts in standalone and texture-pack archives. */
    fun fromArchive(files: Map<String, File>): ByteArray? {
        val candidates = files.entries.filter { (path, _) ->
            val name = path.replace('\\', '/').substringAfterLast('/').lowercase(Locale.ROOT)
            name.endsWith(".nfsms") && !name.contains("uninstall") &&
                !name.contains("restore") && !name.contains("remove")
        }
        val matches = ArrayList<Pair<String, ByteArray>>()
        for ((path, file) in candidates) {
            if (file.length() !in 1L..MAX_BYTES) continue
            val bytes = read(file)
            val text = bytes.toString(Charsets.UTF_8).removePrefix("\uFEFF")
            if (!text.lineSequence().any {
                it.trim().split(Regex("\\s+"), limit = 3).take(2) == listOf("update_field", "light_flares_cg")
            }) continue
            val updates = parse(bytes) // reject mixed/unsupported commands; never silently skip
            val name = path.replace('\\', '/').substringAfterLast('/').substringBeforeLast('.')
                .replace(Regex("(?i)[_ -]+install$"), "").replace('_', ' ')
                .replace(Regex("[\\p{Cntrl}]"), "").trim().take(100).ifEmpty { "Flare settings" }
            val normalized = buildString {
                append("# ").append(name).append('\n')
                for (u in updates) append("update_field light_flares_cg ")
                    .append(u.node).append(' ').append(u.field).append(' ').append(u.value).append('\n')
            }.toByteArray(Charsets.UTF_8)
            parse(normalized)
            matches.add(name to normalized)
        }
        if (matches.size > 1) throw IOException("Import only one flare install script at a time")
        return matches.singleOrNull()?.second
    }

    fun name(bytes: ByteArray): String = bytes.toString(Charsets.UTF_8).lineSequence().firstOrNull()
        ?.takeIf { it.startsWith("# ") }?.removePrefix("# ")?.take(100)?.takeIf { it.isNotBlank() }
        ?: "Flare settings"

    private fun activeFile() = File(ModInstaller.modsDir(), "flare.nfsms")
    fun hasActive(): Boolean = activeFile().isFile
    fun active(): ByteArray? = activeFile().let { if (it.isFile) read(it) else null }

    fun replace(bytes: ByteArray?) {
        val file = activeFile()
        if (bytes == null) {
            if (file.exists() && !file.delete()) throw IOException("Cannot remove flare profile")
            return
        }
        parse(bytes)
        val parent = requireNotNull(file.parentFile)
        if (!parent.isDirectory && !parent.mkdirs()) throw IOException("Cannot create $parent")
        val temp = File.createTempFile(".flare-", ".tmp", parent)
        try {
            temp.outputStream().use { it.write(bytes); it.fd.sync() }
            try {
                Files.move(temp.toPath(), file.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING)
            } catch (_: AtomicMoveNotSupportedException) {
                Files.move(temp.toPath(), file.toPath(), StandardCopyOption.REPLACE_EXISTING)
            }
        } finally { temp.delete() }
    }
}
