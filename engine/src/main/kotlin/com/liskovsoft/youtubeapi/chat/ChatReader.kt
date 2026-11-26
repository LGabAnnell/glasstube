// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.liskovsoft.youtubeapi.chat

import com.google.gson.JsonArray
import com.google.gson.JsonElement
import com.google.gson.JsonObject
import com.liskovsoft.googlecommon.common.converters.gson.WithGson
import com.liskovsoft.googlecommon.common.helpers.RetrofitHelper
import io.reactivex.Observable
import retrofit2.Call
import retrofit2.http.Body
import retrofit2.http.Headers
import retrofit2.http.POST

/*
 * Live chat with everything it carries: pictures, badges, emoji, Super Chats and memberships. Upstream's reader keeps
 * only the plain text. Same request, whole answer.
 */
@WithGson
internal interface RawChatApi {
    @Headers("Content-Type: application/json")
    @POST("https://www.youtube.com/youtubei/v1/live_chat/get_live_chat")
    fun get(@Body q: String): Call<JsonObject?>
}

object ChatReader {
    private val api by lazy { RetrofitHelper.create(RawChatApi::class.java) }

    fun open(key: String): Observable<JsonObject> = Observable.create { out ->
        var token: String? = key
        var misses = 0
        while (token != null && !out.isDisposed) {
            val answer = runCatching { RetrofitHelper.get(api.get(LiveChatApiParams.getLiveChatQuery(token!!))) }.getOrNull()
            val chat = answer?.obj("continuationContents")?.obj("liveChatContinuation")
            if (chat == null) {
                if (++misses > 5) break
                if (!pause(3000)) return@create
                continue
            }
            misses = 0
            chat.arr("actions")?.forEach { a -> runCatching { message(a.asJsonObject) }.getOrNull()?.let { if (!out.isDisposed) out.onNext(it) } }
            val c = chat.arr("continuations")?.firstOrNull()?.asJsonObject?.entrySet()?.firstOrNull()?.value?.asJsonObject
            token = c?.str("continuation")
            if (!pause((c?.get("timeoutMs")?.asLong ?: 5000L).coerceIn(500, 10000))) return@create
        }
        if (!out.isDisposed) out.onComplete()
    }

    private fun pause(ms: Long) = try { Thread.sleep(ms); true } catch (e: InterruptedException) { false }

    internal fun message(action: JsonObject): JsonObject? {
        action.obj("removeChatItemAction")?.str("targetItemId")?.let { return JsonObject().apply { addProperty("removed", it) } }
        val item = action.obj("addChatItemAction")?.obj("item") ?: return null
        val (kind, r) = item.entrySet().firstOrNull()?.let { it.key to it.value.asJsonObject } ?: return null
        val o = JsonObject()
        o.addProperty("id", r.str("id"))
        o.addProperty("author", text(r.obj("authorName")))
        o.addProperty("channelId", r.str("authorExternalChannelId"))
        o.addProperty("photo", r.obj("authorPhoto")?.arr("thumbnails")?.lastOrNull()?.asJsonObject?.str("url")?.let { if (it.startsWith("//")) "https:$it" else it })
        o.add("runs", runs(r.obj("message")))
        o.addProperty("text", text(r.obj("message")))
        var role = ""
        val badges = JsonArray()
        r.arr("authorBadges")?.forEach { b ->
            val v = b.asJsonObject.obj("liveChatAuthorBadgeRenderer") ?: return@forEach
            when (v.obj("icon")?.str("iconType")) {
                "OWNER" -> role = "owner"
                "MODERATOR" -> if (role != "owner") role = "moderator"
                "VERIFIED" -> if (role.isEmpty()) role = "verified"
                else -> {
                    if (role.isEmpty()) role = "member"
                    v.obj("customThumbnail")?.arr("thumbnails")?.lastOrNull()?.asJsonObject?.str("url")?.let { badges.add(it) }
                }
            }
        }
        o.addProperty("role", role)
        o.add("badges", badges)
        when (kind) {
            "liveChatTextMessageRenderer" -> {}
            "liveChatPaidMessageRenderer", "liveChatPaidStickerRenderer" -> {
                o.addProperty("amount", text(r.obj("purchaseAmountText")))
                (r.get("bodyBackgroundColor") ?: r.get("moneyChipBackgroundColor"))?.let { o.addProperty("color", it.asLong) }
                (r.get("bodyTextColor") ?: r.get("moneyChipTextColor"))?.let { o.addProperty("ink", it.asLong) }
            }
            "liveChatMembershipItemRenderer" -> {
                o.addProperty("note", listOf(text(r.obj("headerPrimaryText")), text(r.obj("headerSubtext"))).filter { it.isNotEmpty() }.joinToString(" · "))
                if (role.isEmpty()) o.addProperty("role", "member")
            }
            "liveChatSponsorshipsGiftRedemptionAnnouncementRenderer" -> o.addProperty("note", text(r.obj("message")))
            else -> return null
        }
        return o
    }

    private fun runs(m: JsonObject?): JsonArray {
        val out = JsonArray()
        m?.str("simpleText")?.let { out.add(JsonObject().apply { addProperty("t", it) }) }
        m?.arr("runs")?.forEach { e ->
            val r = e.asJsonObject
            val emoji = r.obj("emoji")
            out.add(JsonObject().apply {
                if (emoji == null) addProperty("t", r.str("text"))
                else if (emoji.get("isCustomEmoji")?.asBoolean != true) addProperty("t", emoji.str("emojiId"))
                else {
                    addProperty("img", emoji.obj("image")?.arr("thumbnails")?.lastOrNull()?.asJsonObject?.str("url"))
                    addProperty("t", emoji.arr("shortcuts")?.firstOrNull()?.asString ?: "")
                }
            })
        }
        return out
    }

    private fun text(m: JsonObject?): String = m?.str("simpleText") ?: m?.arr("runs")?.joinToString("") { e ->
        val r = e.asJsonObject
        r.str("text") ?: r.obj("emoji")?.let { if (it.get("isCustomEmoji")?.asBoolean == true) it.arr("shortcuts")?.firstOrNull()?.asString else it.str("emojiId") } ?: ""
    } ?: ""

    private fun JsonObject.obj(k: String): JsonObject? = get(k)?.takeIf { it.isJsonObject }?.asJsonObject
    private fun JsonObject.arr(k: String): JsonArray? = get(k)?.takeIf { it.isJsonArray }?.asJsonArray
    private fun JsonObject.str(k: String): String? = get(k)?.takeIf(JsonElement::isJsonPrimitive)?.asString
}
