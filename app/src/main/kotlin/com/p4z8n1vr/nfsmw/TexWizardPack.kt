package com.p4z8n1vr.nfsmw

import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Locale
import java.util.function.Consumer

/** Imports standard PC MW v5 TPK containers into the existing hash-addressed DDS overlay. */
internal object TexWizardPack {
    private const val ROOT = 0xB3300000.toInt()
    private const val HEADER = 0x33310001
    private const val STREAM = 0x33310003
    private const val INFO = 0x33310004
    private const val PIXELS = 0x33320002
    private const val DXT1 = 0x31545844
    private const val DXT3 = 0x33545844
    private const val DXT5 = 0x35545844
    private const val MAX_IMAGE = 128 * 1024 * 1024
    private const val MAX_TABLE = 16 * 1024 * 1024
    private data class Chunk(val id: Int, val start: Long, val size: Long)
    private data class Record(val hash: Int, val placement: Long, val size: Int,
        val width: Int, val height: Int, val format: Int, val mips: Int)
    private fun invalid(s: String): Nothing = throw IOException("TexWizard: $s")
    private fun u8(b: ByteArray, p: Int) = b[p].toInt() and 255
    private fun u16(b: ByteArray, p: Int) = u8(b,p) or (u8(b,p+1) shl 8)
    private fun i32(b: ByteArray, p: Int) = u16(b,p) or (u16(b,p+2) shl 16)
    private fun u32(b: ByteArray, p: Int) = i32(b,p).toLong() and 0xffffffffL
    private fun read(f: RandomAccessFile, at: Long, n: Int): ByteArray {
        if (n < 0 || at < 0 || at > f.length() - n) invalid("read outside container")
        return ByteArray(n).also { f.seek(at); f.readFully(it) }
    }
    private fun chunks(f: RandomAccessFile, start: Long, end: Long, depth: Int = 0): List<Chunk> {
        if (depth > 12 || start < 0 || end > f.length() || start > end) invalid("invalid chunk tree")
        val out = ArrayList<Chunk>()
        var at = start
        while (at < end) {
            if (end-at < 8) invalid("truncated chunk header at $at")
            val h = read(f,at,8)
            val id = i32(h,0)
            val size = u32(h,4)
            val data = at+8
            if (size > end-data) invalid("chunk extends beyond parent at $at")
            if (id != 0) out.add(Chunk(id,data,size))
            if (out.size > 100000) invalid("too many chunks")
            at = data+size
        }
        return out
    }
    private fun descendants(f: RandomAccessFile, c: Chunk, depth: Int = 0): List<Chunk> {
        if (depth > 12) invalid("nested chunk limit")
        return chunks(f,c.start,c.start+c.size,depth).flatMap { child ->
            if (child.id < 0 && child.id != ROOT) descendants(f,child,depth+1) else listOf(child)
        }
    }
    private fun packRoots(f: RandomAccessFile, list: List<Chunk>, depth: Int = 0): List<Chunk> {
        if (depth > 12) invalid("nested pack limit")
        return list.flatMap { c -> when {
            c.id == ROOT -> listOf(c)
            c.id < 0 -> packRoots(f,chunks(f,c.start,c.start+c.size),depth+1)
            else -> emptyList()
        } }
    }
    private fun record(b: ByteArray, at: Int): Record {
        val fmt = when (u8(b,at+0x4a)) {
            0x22 -> DXT1; 0x24 -> DXT3; 0x26 -> DXT5; 0x20 -> 0
            else -> -1
        }
        return Record(i32(b,at+0x24),u32(b,at+0x30),i32(b,at+0x38),
            u16(b,at+0x44),u16(b,at+0x46),fmt,u8(b,at+0x4e))
    }
    private fun levelSize(r: Record, w: Int, h: Int): Long = if (r.format == 0) w.toLong()*h*4
        else ((w+3L)/4)*((h+3L)/4)*(if(r.format==DXT1) 8 else 16)
    private fun dds(r: Record, bytes: ByteArray): ByteArray {
        if (r.width !in 1..8192 || r.height !in 1..8192 || r.mips !in 1..14 || r.format == -1)
            invalid("unsupported texture format/dimensions for %08x".format(r.hash))
        var w = r.width; var h = r.height; var n = 0L
        repeat(r.mips) {
            n += levelSize(r,w,h)
            w = maxOf(1,w/2); h = maxOf(1,h/2)
        }
        if (n != bytes.size.toLong()) invalid("invalid mip chain for %08x: $n != ${bytes.size}".format(r.hash))
        val header = ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
        fun put(at: Int, value: Int) { header.putInt(at,value) }
        put(0,0x20534444); put(4,124); put(8,0x1007 or
            (if(r.format==0) 8 else 0x80000) or (if(r.mips>1) 0x20000 else 0))
        put(12,r.height); put(16,r.width); put(20,if(r.format==0) r.width*4 else levelSize(r,r.width,r.height).toInt())
        put(28,r.mips); put(76,32)
        if (r.format == 0) {
            put(80,0x41); put(88,32); put(92,0x00ff0000); put(96,0x0000ff00)
            put(100,0x000000ff); put(104,0xff000000.toInt())
        } else { put(80,4); put(84,r.format) }
        put(108,0x1000 or (if(r.mips>1) 0x400008 else 0))
        val out = ByteArray(128+bytes.size)
        System.arraycopy(header.array(),0,out,0,128)
        System.arraycopy(bytes,0,out,128,bytes.size)
        return out
    }
    private fun table(f: RandomAccessFile, c: Chunk, stride: Int): ByteArray {
        if (c.size <= 0 || c.size > MAX_TABLE || c.size % stride != 0L) invalid("invalid table %08x".format(c.id))
        return read(f,c.start,c.size.toInt())
    }
    private fun hashExact(name: String): Int {
        if (name.startsWith("0x",true)) return name.substring(2).toUIntOrNull(16)?.toInt() ?: invalid("invalid hash $name")
        if (name.isBlank()) invalid("empty texture name")
        var h = -1
        for (b in name.toByteArray(Charsets.ISO_8859_1)) h = h*33+(b.toInt() and 255)
        return h
    }
    private fun unpack(data: ByteArray, expected: Int): ByteArray {
        if (expected !in 156..MAX_IMAGE || data.size < 4) invalid("invalid streaming texture size")
        val magic = String(data,0,4,Charsets.US_ASCII)
        return when (magic) {
            "JDLZ" -> {
                if (data.size < 18 || i32(data,8)!=expected || i32(data,12) !in 18..data.size) invalid("invalid JDLZ header")
                try { CarConverter.jdlzDecode(data) } catch (e: RuntimeException) { throw IOException("TexWizard: invalid JDLZ texture",e) }
            }
            "RAWW" -> {
                if(data.size < 16 || i32(data,8)!=expected || expected>data.size-16) invalid("invalid RAWW header")
                data.copyOfRange(16,16+expected)
            }
            "HUFF", "COMP", "LZMA" -> invalid("unsupported streaming compression $magic")
            else -> if (data.size==expected) data else invalid("unknown streaming compression $magic")
        }
    }
    fun convert(meta: JSONObject, bin: File, work: File, log: Consumer<String>, rawDir: File? = null): Int {
        val pairs = meta.optJSONArray("textures") ?: invalid("meta.json has no textures array")
        if (pairs.length() !in 1..100000) invalid("invalid mapping count")
        val mappings = LinkedHashMap<Int, Int>()
        for (i in 0 until pairs.length()) {
            val pair = pairs.optJSONArray(i) ?: invalid("invalid mapping #$i")
            if (pair.length()!=2) invalid("invalid mapping #$i")
            val old = pair.optString(0).trim(); val replacement = pair.optString(1).trim()
            val source = hashExact(replacement)
            val dest = if(old.startsWith("0x",true)) hashExact(old) else TexturePacks.hash(old)
            mappings[dest]=source
        }
        val bySource = mappings.entries.groupBy({it.value},{it.key})
        val made = HashSet<Int>()
        val candidates = HashMap<Int, MutableSet<Int>>()
        for ((src,dests) in bySource) {
            candidates.getOrPut(src){linkedSetOf()}.addAll(dests)
        }
        val rawMade = HashSet<Int>()
        fun emit(r: Record, data: () -> ByteArray) {
            val wanted = candidates[r.hash]?.filter { it !in made }.orEmpty()
            val exportRaw = rawDir != null && r.hash !in rawMade
            if (wanted.isEmpty() && !exportRaw) return
            if (r.size !in 1..MAX_IMAGE) invalid("texture too large or empty")
            val original = dds(r,data())
            if (exportRaw) {
                if (rawDir.usableSpace < original.size.toLong() + 64*1024*1024L) invalid("not enough storage for SunSet resources")
                File(rawDir,String.format(Locale.ROOT,"%08x.dds",r.hash)).writeBytes(original)
                rawMade.add(r.hash)
            }
            if (wanted.isEmpty()) return
            val image = TexturePacks.shrink(original) ?: invalid("DDS conversion failed for %08x".format(r.hash))
            for (dest in wanted) {
                if (work.usableSpace < image.size.toLong() + 64*1024*1024L) invalid("not enough storage")
                File(work,String.format(Locale.ROOT,"%08x.dds",dest)).writeBytes(image)
                made.add(dest)
            }
            if (made.size % 25 == 0 || made.size==mappings.size) log.accept("pack TexWizard: ${made.size}/${mappings.size}")
        }
        RandomAccessFile(bin,"r").use { f ->
            val roots = packRoots(f,chunks(f,0,f.length()))
            if (roots.isEmpty()) invalid("no standard TPK root")
            for (root in roots) {
                val all = descendants(f,root)
                val head = all.singleOrNull { it.id==HEADER } ?: invalid("missing pack header")
                if (head.size<4 || i32(read(f,head.start,4),0)!=5) invalid("unsupported TPK version")
                val raw = all.singleOrNull { it.id==INFO }
                val streaming = all.singleOrNull { it.id==STREAM }
                if (raw!=null && streaming!=null) invalid("ambiguous TPK tables")
                if (raw!=null) {
                    val pixel = all.singleOrNull { it.id==PIXELS } ?: invalid("missing TPK image data")
                    if(pixel.size<0x78 || read(f,pixel.start,0x78).any{it!=0x11.toByte()}) invalid("unsupported TPK data alignment")
                    val records = table(f,raw,0x7c)
                    for (at in records.indices step 0x7c) {
                        val r=record(records,at)
                        emit(r) {
                            val available=pixel.size-0x78
                            if(r.placement>available || r.size.toLong()>available-r.placement) invalid("texture outside image chunk")
                            read(f,pixel.start+0x78+r.placement,r.size)
                        }
                    }
                } else if (streaming!=null) {
                    val entries=table(f,streaming,24)
                    for(at in entries.indices step 24) {
                        val hash=i32(entries,at)
                        if(candidates[hash]?.any{it !in made}!=true && (rawDir == null || hash in rawMade)) continue
                        val off=u32(entries,at+4); val size=i32(entries,at+8); val expected=i32(entries,at+12)
                        if(size !in 1..MAX_IMAGE || expected !in 156..MAX_IMAGE || off>root.size+8 || size.toLong()>root.size+8-off) invalid("invalid streaming entry")
                        val blob=unpack(read(f,root.start-8+off,size),expected)
                        val r=record(blob,blob.size-156)
                        if(r.hash!=hash) invalid("streaming hash mismatch")
                        emit(r) {
                            if(r.size>blob.size-156) invalid("streaming image outside blob")
                            blob.copyOfRange(0,r.size)
                        }
                    }
                } else invalid("missing TPK texture table")
            }
        }
        if(made.size!=mappings.size) invalid("converted ${made.size}/${mappings.size}; missing ${mappings.keys.filter{it !in made}.take(8).joinToString { "%08x".format(it) }}")
        if (rawDir != null) {
            if (rawMade.isEmpty()) invalid("SunSet: no source textures exported")
            log.accept("pack SunSet: ${rawMade.size} original textures exported")
        }
        return made.size
    }
}
