// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package glasstube

import com.google.gson.Gson
import com.google.gson.JsonArray
import com.google.gson.JsonElement
import com.google.gson.JsonNull
import com.google.gson.JsonObject
import com.google.gson.JsonParser
import com.liskovsoft.mediaserviceinterfaces.ServiceManager
import com.liskovsoft.mediaserviceinterfaces.data.*
import com.liskovsoft.mediaserviceinterfaces.oauth.Account
import com.liskovsoft.googlecommon.service.oauth.YouTubeAccount
import com.liskovsoft.sharedutils.helpers.Helpers
import com.liskovsoft.sharedutils.prefs.GlobalPreferences
import com.liskovsoft.youtubeapi.browse.v2.ShortsFeed
import com.liskovsoft.youtubeapi.browse.v2.Subscriptions
import com.liskovsoft.youtubeapi.chat.ChatReader
import com.liskovsoft.youtubeapi.comments.CommentWriter
import com.liskovsoft.youtubeapi.service.YouTubeServiceManager
import glasstube.shim.DesktopContext
import io.reactivex.Observable
import io.reactivex.android.plugins.RxAndroidPlugins
import io.reactivex.disposables.Disposable
import io.reactivex.plugins.RxJavaPlugins
import io.reactivex.schedulers.Schedulers
import java.io.File
import java.io.PrintStream
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicInteger

/*
 * Bridge between the Qt app and SmartTube's MediaServiceCore.
 * One JSON object per line. In:  {"id":1,"method":"section","params":{"name":"home"}}
 * Out: {"id":1,"part":…} any number of times, then {"id":1,"result":…} or {"id":1,"error":"…"};
 *      {"event":"…",…} at any time. Nothing else is ever written to stdout.
 */

private lateinit var out: PrintStream
private lateinit var services: ServiceManager
private val running = ConcurrentHashMap<Int, Disposable>()
private fun watchErrors() = RxJavaPlugins.setErrorHandler {
    val e = it.cause ?: it
    if (e is LinkageError) System.err.println("engine: missing Android stand-in: $e at ${e.stackTrace.take(4).joinToString(" < ")}")
    else if (System.getenv("GLASSTUBE_ENGINE_LOG") != null) e.printStackTrace()
}
private var signIn: Disposable? = null
private var chat: Disposable? = null

private fun send(o: JsonObject) = synchronized(out) { out.println(o.toString()); out.flush() }

/** Objects the app refers back to ("more of this group", "like this item"), oldest dropped first. */
private object Handles {
    private val next = AtomicInteger()
    private val map = object : LinkedHashMap<String, Any>(1024, .75f, true) {
        override fun removeEldestEntry(e: MutableMap.MutableEntry<String, Any>) = size > 6000
    }
    fun put(v: Any): String = synchronized(map) { ("h" + next.incrementAndGet()).also { map[it] = v } }
    fun get(h: String): Any = synchronized(map) { map[h] } ?: throw IllegalStateException("This list is too old; reload the page.")
}

// ---------------------------------------------------------------- JSON

private fun obj(vararg p: Pair<String, Any?>) = JsonObject().apply {
    for ((k, v) in p) when (v) {
        null -> {}
        is JsonElement -> add(k, v)
        is Boolean -> addProperty(k, v)
        is Number -> addProperty(k, v)
        else -> addProperty(k, v.toString())
    }
}

private fun <T> Iterable<T>.arr(f: (T) -> JsonElement) = JsonArray().also { a -> forEach { a.add(f(it)) } }

private fun item(i: MediaItem): JsonObject = obj(
    "h" to Handles.put(i), "type" to i.type, "videoId" to i.videoId, "title" to i.title, "info" to i.secondTitle, "author" to i.author,
    "channelId" to i.channelId, "playlistId" to i.playlistId, "reloadKey" to i.reloadPageKey, "durationMs" to i.durationMs, "badge" to i.badgeText,
    "image" to i.cardImageUrl, "live" to i.isLive, "upcoming" to i.isUpcoming, "shorts" to i.isShorts, "watched" to i.percentWatched,
    "startSec" to i.startTimeSeconds, "new" to i.hasNewContent(), "feedback" to (i.feedbackToken != null), "uploads" to i.hasUploads(), "preview" to i.videoPreviewUrl)

private fun group(g: MediaGroup): JsonObject = obj(
    "h" to Handles.put(g), "title" to g.title, "type" to g.type, "channelId" to g.channelId, "more" to !g.nextPageKey.isNullOrEmpty(),
    "items" to (g.mediaItems ?: emptyList()).filterNotNull().arr(::item))

private fun comment(c: CommentItem): JsonObject = obj(
    "h" to Handles.put(c), "id" to c.id, "text" to c.message, "author" to c.authorName, "photo" to c.authorPhoto, "age" to c.publishedDate,
    "likes" to c.likeCount, "liked" to c.isLiked, "replies" to c.replyCount, "repliesKey" to c.nestedCommentsKey)

private fun metadata(m: MediaItemMetadata): JsonObject = obj(
    "h" to Handles.put(m), "videoId" to m.videoId, "title" to m.title, "info" to m.secondTitle, "description" to m.description, "author" to m.author,
    "authorImage" to m.authorImageUrl, "views" to m.viewCount, "likes" to m.likeCount, "dislikes" to m.dislikeCount, "subscribers" to m.subscriberCount,
    "published" to m.publishedDate, "subscribed" to m.isSubscribed, "live" to m.isLive, "upcoming" to m.isUpcoming, "channelId" to m.channelId,
    "likeStatus" to m.likeStatus, "chatKey" to m.liveChatKey, "commentsKey" to m.commentsKey, "durationMs" to m.durationMs, "watched" to m.percentWatched,
    "next" to m.nextVideo?.let(::item),
    "playlist" to m.playlistInfo?.let { obj("id" to it.playlistId, "title" to it.title, "size" to it.size) },
    "chapters" to (m.chapters ?: emptyList()).arr { obj("title" to it.title, "startMs" to it.startTimeMs, "image" to it.cardImageUrl) },
    "suggestions" to (m.suggestions ?: emptyList()).filterNotNull().arr(::group))

private fun account(a: Account) = obj("id" to a.id, "name" to a.name, "email" to a.email, "image" to a.avatarImageUrl, "selected" to a.isSelected)

private fun accounts(): JsonObject {
    val s = services.signInService
    return obj("signed" to s.isSigned, "accounts" to (s.accounts ?: emptyList()).filterNotNull().arr(::account))
}

private fun formats(f: MediaItemFormatInfo): JsonObject {
    val board = runCatching { f.createStoryboard() }.getOrNull()
    return obj(
        "videoId" to f.videoId, "unplayable" to f.isUnplayable, "reason" to f.playabilityReason, "live" to f.isLive, "hls" to f.hlsManifestUrl,
        "dash" to f.dashManifestUrl, "lengthSec" to f.lengthSeconds, "client" to f.clientInfo?.clientName, "userAgent" to f.clientInfo?.userAgent,
        "sabr" to f.containsSabrFormats(), "hasDash" to f.containsDashFormats(),
        "formats" to ((f.adaptiveFormats ?: emptyList()) + (f.urlFormats ?: emptyList())).filterNotNull().arr {
            obj("itag" to it.iTag, "mime" to it.mimeType, "url" to it.url, "height" to it.height, "fps" to it.fps, "bitrate" to it.bitrate, "label" to it.qualityLabel,
                "language" to it.language, "clen" to it.clen)
        },
        "subtitles" to (f.subtitles ?: emptyList()).filterNotNull().arr { obj("url" to it.baseUrl, "code" to it.languageCode, "name" to it.name, "type" to it.type) },
        "storyboard" to board?.let { b ->
            val size = b.groupSize ?: return@let null
            obj("eachMs" to size.durationEachMS, "width" to size.width, "height" to size.height, "rows" to size.rowCount, "cols" to size.colCount,
                "start" to size.startNum, "groupMs" to b.groupDurationMS,
                "urls" to (0 until 60).mapNotNull { runCatching { b.getGroupUrl(it) }.getOrNull() }.arr { com.google.gson.JsonPrimitive(it) })
        })
}

// ---------------------------------------------------------------- calls

private class Params(private val o: JsonObject) {
    fun str(k: String): String = o[k]?.takeIf { it.isJsonPrimitive }?.asString ?: throw IllegalArgumentException("missing $k")
    fun opt(k: String): String? = o[k]?.takeIf { it.isJsonPrimitive }?.asString
    fun int(k: String, d: Int = 0): Int = o[k]?.takeIf { it.isJsonPrimitive }?.asInt ?: d
    fun bool(k: String): Boolean = o[k]?.takeIf { it.isJsonPrimitive }?.asBoolean ?: false
    inline fun <reified T> handle(k: String): T = Handles.get(str(k)) as? T ?: throw IllegalArgumentException("wrong kind of $k")
}

/** Passes every emission on as a part; the result is empty. */
private fun <T> stream(id: Int, o: Observable<T>?, f: (T) -> JsonElement): JsonElement {
    if (o == null) throw IllegalStateException("Nothing found")
    var n = 0
    var failure: Throwable? = null
    val done = java.util.concurrent.CountDownLatch(1)
    watchErrors() // the engine installs its own, which drops linkage errors
    running[id] = o.doOnDispose { done.countDown() }.subscribe(
        { n++; send(obj("id" to id, "part" to f(it))) }, { failure = it; done.countDown() }, { done.countDown() })
    if (!done.await(90, java.util.concurrent.TimeUnit.SECONDS)) {
        running.remove(id)?.dispose()
        throw IllegalStateException("YouTube did not answer in time.")
    }
    running.remove(id)
    failure?.let { if (n == 0) throw it }
    return obj("parts" to n)
}

private fun groups(id: Int, o: Observable<List<MediaGroup>>?) = stream(id, o) { l -> l.filterNotNull().arr(::group) }
private fun one(id: Int, o: Observable<MediaGroup>?) = stream(id, o) { g -> listOf(g).arr(::group) }
/** For actions: Observable<Void> completes without a value. */
private fun act(o: Observable<*>?): JsonElement { o?.ignoreElements()?.blockingAwait(); return obj("ok" to true) }

/** A MediaItem that only knows its video; enough for rating. */
private fun only(videoId: String): MediaItem = java.lang.reflect.Proxy.newProxyInstance(MediaItem::class.java.classLoader, arrayOf(MediaItem::class.java)) { _, m, _ ->
    when {
        m.name == "getVideoId" -> videoId
        m.returnType == Boolean::class.javaPrimitiveType -> false
        m.returnType == Int::class.javaPrimitiveType -> 0
        m.returnType == Long::class.javaPrimitiveType -> 0L
        m.returnType == Double::class.javaPrimitiveType -> 0.0
        else -> null
    }
} as MediaItem

private fun section(id: Int, p: Params): JsonElement {
    val c = services.contentService
    return when (val n = p.str("name")) {
        "home" -> groups(id, c.homeObserve)
        "trending" -> groups(id, c.trendingObserve)
        "kids" -> groups(id, c.kidsHomeObserve)
        "sports" -> groups(id, c.sportsObserve)
        "live" -> groups(id, c.liveObserve)
        "music" -> groups(id, c.musicObserve)
        "news" -> groups(id, c.newsObserve)
        "gaming" -> groups(id, c.gamingObserve)
        "shorts" -> one(id, c.shortsObserve)
        "subscriptions" -> one(id, c.subscriptionsObserve)
        "history" -> one(id, c.historyObserve)
        "myvideos" -> one(id, c.myVideosObserve)
        "playlists" -> one(id, c.playlistsObserve)
        "notifications" -> one(id, services.notificationsService.notificationItemsObserve)
        "channels" -> one(id, when (p.opt("sort")) {
            "name" -> c.subscribedChannelsByNameObserve
            "viewed" -> c.subscribedChannelsByLastViewedObserve
            else -> c.subscribedChannelsByNewContentObserve
        })
        else -> throw IllegalArgumentException("unknown section $n")
    }
}

private fun call(id: Int, method: String, p: Params): JsonElement {
    val content = services.contentService
    val media = services.mediaItemService
    return when (method) {
        "ping" -> obj("ok" to true)
        "accounts" -> accounts()
        "signIn" -> {
            signIn?.dispose()
            signIn = services.signInService.signInObserve().subscribeOn(Schedulers.io()).subscribe(
                { code -> send(obj("event" to "signInCode", "code" to code, "url" to "https://youtube.com/activate")) },
                { e -> send(obj("event" to "signInFailed", "error" to text(e))) },
                { send(obj("event" to "signedIn", "accounts" to accounts())) })
            obj("ok" to true)
        }
        "cancelSignIn" -> { signIn?.dispose(); signIn = null; obj("ok" to true) }
        "selectAccount" -> {
            val want = p.int("id", -1)
            services.signInService.selectAccount(services.signInService.accounts?.firstOrNull { it != null && it.id == want })
            services.invalidateCache()
            accounts()
        }
        "removeAccount" -> {
            services.signInService.accounts?.firstOrNull { it != null && it.id == p.int("id", -1) }?.let { services.signInService.removeAccount(it) }
            services.invalidateCache()
            accounts()
        }
        "section" -> section(id, p)
        "subscribed" -> {
            val list = Subscriptions.load(p.opt("sort") == "name")
            obj("channels" to list.arr { c -> obj("h" to c.item?.let { Handles.put(it) }, "channelId" to c.id, "title" to c.title, "image" to c.image, "new" to c.fresh, "durationMs" to -1) },
                "tv" to Subscriptions.tv, "named" to Subscriptions.named, "guide" to Subscriptions.guide)
        }
        "channelIn" -> obj("id" to Subscriptions.channelIn(p.str("token")))
        "shortsFeed" -> obj("next" to ShortsFeed.load(p.opt("token")) { s -> send(obj("id" to id, "part" to listOf(s).arr(::item))) })
        "more" -> one(id, content.continueGroupObserve(p.handle<MediaGroup>("group")))
        "open" -> one(id, content.getGroupObserve(p.handle<MediaItem>("item")))
        "channel" -> groups(id, content.getChannelObserve(p.str("channelId")))
        "channelItem" -> groups(id, content.getChannelObserve(p.handle<MediaItem>("item")))
        "channelSearch" -> one(id, content.getChannelSearchObserve(p.str("channelId"), p.str("query")))
        "search" -> groups(id, content.getSearchObserve(p.str("query"), p.int("options")))
        "searchTags" -> (content.getSearchTags(p.str("query")) ?: emptyList()).filterNotNull().arr { com.google.gson.JsonPrimitive(it) }
        "metadata" -> metadata(p.opt("item")?.let { media.getMetadata(Handles.get(it) as MediaItem) } ?: p.opt("playlistId")?.let { media.getMetadata(p.str("videoId"), it, p.int("index"), null) } ?: media.getMetadata(p.str("videoId"))
            ?: throw IllegalStateException("No details for this video"))
        "formats" -> formats(media.getFormatInfo(p.str("videoId")) ?: throw IllegalStateException("No streams for this video"))
        "storyboard" -> {
            val b = media.getStoryboard(p.str("videoId"))
            b?.groupSize?.let { s -> obj("eachMs" to s.durationEachMS, "width" to s.width, "height" to s.height, "rows" to s.rowCount, "cols" to s.colCount,
                "start" to s.startNum, "groupMs" to b.groupDurationMS, "urls" to (0 until 60).mapNotNull { runCatching { b.getGroupUrl(it) }.getOrNull() }.arr { com.google.gson.JsonPrimitive(it) }) } ?: JsonNull.INSTANCE
        }
        "comments" -> {
            val g = services.commentsService.getCommentsObserve(p.str("key")).blockingFirst()
            obj("comments" to (g.comments ?: emptyList()).filterNotNull().filter { !it.message.isNullOrEmpty() }.arr(::comment), "next" to g.nextCommentsKey)
        }
        "commentCreate" -> obj("id" to CommentWriter.create(p.str("videoId"), p.str("text")))
        "commentReply" -> obj("id" to CommentWriter.reply(p.str("videoId"), p.str("parentId"), p.str("text")))
        "commentDelete" -> { CommentWriter.delete(p.str("videoId"), p.str("id")); obj("ok" to true) }
        "commentLike" -> act(services.commentsService.toggleLikeObserve(p.str("key")))
        "commentDislike" -> act(services.commentsService.toggleDislikeObserve(p.str("key")))
        "rate" -> {
            val i = only(p.str("videoId"))
            act(when (p.str("value")) {
                "like" -> media.setLikeObserve(i)
                "unlike" -> media.removeLikeObserve(i)
                "dislike" -> media.setDislikeObserve(i)
                else -> media.removeDislikeObserve(i)
            })
        }
        "subscribe" -> act(if (p.bool("on")) media.subscribeObserve(p.str("channelId")) else media.unsubscribeObserve(p.str("channelId")))
        "notInterested" -> act(media.markAsNotInterestedObserve(p.handle<MediaItem>("item").feedbackToken))
        "notRecommendChannel" -> act(media.markAsNotInterestedObserve(p.handle<MediaItem>("item").feedbackToken2))
        "playlistsFor" -> (media.getPlaylistsInfo(p.str("videoId")) ?: emptyList()).filterNotNull().arr { obj("id" to it.playlistId, "title" to it.title, "selected" to it.isSelected, "size" to it.size) }
        "playlistAdd" -> act(media.addToPlaylistObserve(p.str("playlistId"), p.str("videoId")))
        "playlistRemove" -> act(media.removeFromPlaylistObserve(p.str("playlistId"), p.str("videoId")))
        "playlistCreate" -> act(media.createPlaylistObserve(p.str("name"), p.opt("videoId")))
        "playlistRename" -> act(media.renamePlaylistObserve(p.str("playlistId"), p.str("name")))
        "playlistDelete" -> act(media.removePlaylistObserve(p.str("playlistId")))
        "historyPosition" -> act(media.updateHistoryPositionObserve(p.str("videoId"), p.str("seconds").toFloat()))
        "historyEnable" -> { content.enableHistory(p.bool("on")); obj("ok" to true) }
        "historyClear" -> { content.clearHistory(); obj("ok" to true) }
        "chatOpen" -> {
            chat?.dispose()
            chat = ChatReader.open(p.str("key")).subscribeOn(Schedulers.io()).subscribe(
                { c -> send(c.apply { addProperty("event", "chat"); addProperty("key", p.str("key")) }) },
                { e -> send(obj("event" to "chatEnded", "key" to p.str("key"), "error" to text(e))) },
                { send(obj("event" to "chatEnded", "key" to p.str("key"))) })
            obj("ok" to true)
        }
        "chatClose" -> { chat?.dispose(); chat = null; obj("ok" to true) }
        "pair" -> obj("ok" to services.remoteControlService.registerPairingCode(p.str("code")))
        else -> throw IllegalArgumentException("unknown method $method")
    }
}

private fun text(t: Throwable): String {
    var e = t
    while (e.cause != null && e.cause !== e) e = e.cause!!
    if (e is IllegalStateException && e.message?.endsWith("result is null") == true) return "Nothing here."
    return when (e) {
        is java.net.UnknownHostException, is java.net.ConnectException -> "No connection to YouTube."
        is java.net.SocketTimeoutException -> "YouTube did not answer in time."
        else -> e.message?.lineSequence()?.first()?.take(300) ?: e.javaClass.simpleName
    }
}

/** SmartTube reads the saved accounts on a thread of its own; answering sooner would say that nobody is signed in. */
private fun awaitAccounts() {
    val saved = mutableListOf<YouTubeAccount>()
    runCatching {
        Helpers.splitArray(GlobalPreferences.sInstance.mediaServiceAccountData)?.forEach { s ->
            YouTubeAccount.from(s)?.let { a -> if (a !in saved) saved += a }
        }
    }
    val until = System.nanoTime() + 3_000_000_000
    while ((services.signInService.accounts?.size ?: 0) < saved.size && System.nanoTime() < until) Thread.sleep(5)
}

fun main(args: Array<String>) {
    out = System.out
    System.setOut(System.err) // anything the engine prints must not mix with the protocol
    val data = File(args.getOrNull(0) ?: error("usage: engine DATA_DIR CACHE_DIR"))
    val cache = File(args.getOrNull(1) ?: data.path)
    RxAndroidPlugins.setInitMainThreadSchedulerHandler { Schedulers.single() }
    watchErrors()
    // RxJava does not pass linkage errors on; without this a missing Android class would only show as silence.
    Thread.setDefaultUncaughtExceptionHandler { t, e -> System.err.println("engine: ${t.name}: $e at ${e.stackTrace.take(4).joinToString(" < ")}") }
    RxJavaPlugins.setScheduleHandler { r ->
        Runnable {
            try { r.run() } catch (e: LinkageError) {
                System.err.println("engine: missing Android stand-in: $e at ${e.stackTrace.take(5).joinToString(" < ")}")
                throw e
            }
        }
    }
    services = YouTubeServiceManager.instance()
    GlobalPreferences.instance(DesktopContext(data, cache))
    awaitAccounts()
    val pool = Executors.newCachedThreadPool { r -> Thread(r).apply { isDaemon = true } }
    send(obj("event" to "ready"))
    for (line in System.`in`.bufferedReader().lineSequence()) {
        val req = runCatching { JsonParser.parseString(line).asJsonObject }.getOrNull() ?: continue
        val id = req["id"]?.asInt ?: continue
        val method = req["method"]?.asString ?: continue
        if (method == "cancel") { running.remove(req["params"]?.asJsonObject?.get("id")?.asInt ?: -1)?.dispose(); continue }
        pool.execute {
            try {
                send(obj("id" to id, "result" to call(id, method, Params(req["params"]?.takeIf { it.isJsonObject }?.asJsonObject ?: JsonObject()))))
            } catch (t: Throwable) {
                if (System.getenv("GLASSTUBE_ENGINE_LOG") != null) t.printStackTrace()
                send(obj("id" to id, "error" to text(t)))
            }
        }
    }
    // The app is gone. The engine's own threads would keep the process alive for a minute.
    kotlin.system.exitProcess(0)
}
