// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.liskovsoft.youtubeapi.comments

import com.google.gson.Gson
import com.google.gson.JsonElement
import com.google.gson.JsonObject
import com.liskovsoft.googlecommon.common.converters.gson.WithGson
import com.liskovsoft.googlecommon.common.helpers.RetrofitHelper
import com.liskovsoft.youtubeapi.common.helpers.PostDataHelper
import okio.Buffer
import retrofit2.Call
import retrofit2.http.Body
import retrofit2.http.Headers
import retrofit2.http.POST
import java.net.URLEncoder

/*
 * Writing comments, which SmartTube's engine does not do. The request layouts follow NewTube
 * (https://github.com/aleixrodriala/MediaServiceCore, MIT, (c) yuliskov and contributors).
 * In this package so it can use the engine's internal helpers; upstream stays unmodified.
 */
@WithGson
internal interface CommentWriteApi {
    @Headers("Content-Type: application/json")
    @POST("https://www.youtube.com/youtubei/v1/comment/create_comment")
    fun create(@Body q: String): Call<JsonObject?>

    @Headers("Content-Type: application/json")
    @POST("https://www.youtube.com/youtubei/v1/comment/create_comment_reply")
    fun reply(@Body q: String): Call<JsonObject?>

    @Headers("Content-Type: application/json")
    @POST("https://www.youtube.com/youtubei/v1/comment/perform_comment_action")
    fun action(@Body q: String): Call<JsonObject?>
}

object CommentWriter {
    private val api = RetrofitHelper.create(CommentWriteApi::class.java)

    /** The new comment's id, or null when YouTube accepted it without naming it. */
    fun create(videoId: String, text: String): String? =
        posted(api.create(query("createCommentParams", Proto().string(2, videoId).message(5, Proto()).varint(10, 7), text)))

    fun reply(videoId: String, parentId: String, text: String): String? =
        posted(api.reply(query("createReplyParams", Proto().string(2, videoId).string(4, parentId).message(5, Proto().varint(1, 0)).varint(10, 7), text)))

    /** A reply's id is "parentId.replyId". */
    fun delete(videoId: String, commentId: String) {
        val params = Proto().varint(1, 6).varint(2, 2).string(3, commentId).string(5, videoId).encoded()
        check(RetrofitHelper.getWithErrors(api.action(PostDataHelper.createQueryTV("\"actions\":[\"$params\"]"))))
    }


    private fun query(key: String, params: Proto, text: String) =
        PostDataHelper.createQueryTV("\"$key\":\"${params.encoded()}\",\"commentText\":${Gson().toJson(text)}")

    private fun posted(call: Call<JsonObject?>): String? {
        val answer = RetrofitHelper.getWithErrors(call)
        check(answer)
        return find(answer, "commentId")?.takeIf { it.isJsonPrimitive }?.asString
    }

    private fun check(answer: JsonObject?) {
        if (answer == null) throw IllegalStateException("YouTube did not answer.")
        val status = find(answer, "actionResult")?.takeIf { it.isJsonObject }?.asJsonObject?.get("status")?.asString
        if (status != null && status != "STATUS_SUCCEEDED") throw IllegalStateException("YouTube refused the comment ($status).")
        if (status == null && find(answer, "commentRenderer") == null)
            throw IllegalStateException("YouTube did not confirm the comment. Check on youtube.com before trying again.")
    }

    private fun find(e: JsonElement?, key: String): JsonElement? {
        when {
            e == null -> return null
            e.isJsonObject -> {
                e.asJsonObject.get(key)?.let { return it }
                for ((_, v) in e.asJsonObject.entrySet()) find(v, key)?.let { return it }
            }
            e.isJsonArray -> for (v in e.asJsonArray) find(v, key)?.let { return it }
        }
        return null
    }

    /** Just enough protobuf: varints, strings and nested messages. */
    private class Proto {
        val b = Buffer()
        fun varint(f: Int, v: Int) = apply { tag(f, 0); write(v.toLong()) }
        fun string(f: Int, v: String) = apply { val u = v.toByteArray(); tag(f, 2); write(u.size.toLong()); b.write(u) }
        fun message(f: Int, v: Proto) = apply { tag(f, 2); write(v.b.size); b.writeAll(v.b) }
        fun encoded(): String = URLEncoder.encode(b.readByteString().base64(), "UTF-8")
        private fun tag(f: Int, t: Int) = write(((f shl 3) or t).toLong())
        private fun write(n: Long) {
            var v = n
            while (v and 0x7FL.inv() != 0L) { b.writeByte(((v and 0x7F) or 0x80).toInt()); v = v ushr 7 }
            b.writeByte(v.toInt())
        }
    }
}
