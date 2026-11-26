// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.liskovsoft.youtubeapi.browse.v2

import com.liskovsoft.googlecommon.common.helpers.RetrofitHelper
import com.liskovsoft.mediaserviceinterfaces.data.MediaGroup
import com.liskovsoft.mediaserviceinterfaces.data.MediaItem
import com.liskovsoft.youtubeapi.browse.v2.gen.*
import com.liskovsoft.youtubeapi.common.helpers.PostDataHelper
import com.liskovsoft.youtubeapi.common.models.gen.getBrowseId
import com.liskovsoft.youtubeapi.common.models.gen.getOptimalResThumbnailUrl
import com.liskovsoft.youtubeapi.common.models.impl.mediagroup.MediaGroupOptions
import com.liskovsoft.youtubeapi.common.models.impl.mediaitem.TabMediaItem
import java.net.URLDecoder
import java.util.Base64

/**
 * The subscribed channels with their ids. Upstream gives them only a page token, which is enough to open one on a TV
 * but not to know which channel it is.
 */
object Subscriptions {
    class Channel(val id: String?, val title: String?, val image: String?, val fresh: Boolean, val item: MediaItem?)

    /** How many each source knew; for telling why a list is empty. */
    var tv = 0; private set
    var named = 0; private set
    var guide = 0; private set

    private val api by lazy { RetrofitHelper.create(BrowseApi::class.java) }
    private val channelId = Regex("UC[A-Za-z0-9_-]{22}(?![A-Za-z0-9_-])")
    private val packed = Regex("[A-Za-z0-9_+/-]{24,}")

    /** The channel a page token is for: it is written inside, packed once or twice. */
    fun channelIn(s: String?, depth: Int = 0): String? {
        if (s.isNullOrEmpty()) return null
        channelId.find(s)?.let { return it.value }
        if (depth >= 3) return null
        val plain = runCatching { URLDecoder.decode(s, "UTF-8") }.getOrDefault(s)
        if (plain != s) channelIn(plain, depth)?.let { return it }
        for (m in packed.findAll(plain)) {
            val t = m.value.replace('+', '-').replace('/', '_').trimEnd('=')
            for (cut in 0..3) { // where one packed text ends inside another is not always known
                if (t.length - cut < 24) break
                val bytes = runCatching { Base64.getUrlDecoder().decode(t.dropLast(cut)) }.getOrNull() ?: continue
                channelIn(String(bytes, Charsets.ISO_8859_1), depth + 1)?.let { return it }
                break
            }
        }
        return null
    }

    fun load(byName: Boolean): List<Channel> {
        val options = MediaGroupOptions.create(MediaGroup.TYPE_CHANNEL_UPLOADS)
        val found = LinkedHashMap<String, Channel>() // by id, or by name where there is none
        val tabs = runCatching { RetrofitHelper.get(api.getBrowseResultTV(BrowseApiHelper.getSubscriptionsQuery(options.clientTV)))?.getTabs() }.getOrNull() ?: emptyList()
        tv = 0; named = 0; guide = 0
        tabs.filterNotNull().forEachIndexed { i, t ->
            if (i == 0 && t.getThumbnails() == null) return@forEachIndexed // all of them together
            tv++
            val id = t.getBrowseId()?.takeIf { it.startsWith("UC") } ?: channelIn(t.getParams()) ?: channelIn(t.getReloadToken())
            if (id != null) named++
            found.putIfAbsent(id ?: ("name:" + t.getTitle()), Channel(id, t.getTitle(), t.getThumbnails()?.getOptimalResThumbnailUrl(), t.hasNewContent(), TabMediaItem(t, MediaGroup.TYPE_CHANNEL_UPLOADS)))
        }
        if (found.values.any { it.id == null } || found.isEmpty()) {
            val g = runCatching { RetrofitHelper.get(api.getGuideResult(PostDataHelper.createQueryWeb(""))) }.getOrNull()
            for (it in ((g?.getFirstSubs() ?: emptyList()) + (g?.getCollapsibleSubs() ?: emptyList())).filterNotNull()) {
                val id = it.getBrowseId()?.takeIf { b -> b.startsWith("UC") } ?: continue
                guide++
                val known = found.remove("name:" + it.getTitle())
                found.putIfAbsent(id, Channel(id, it.getTitle(), known?.image ?: it.getThumbnails()?.getOptimalResThumbnailUrl(), known?.fresh ?: it.hasNewContent(), known?.item))
            }
        }
        val list = found.values.sortedBy { it.title?.lowercase() ?: "" }
        return if (byName) list else list.sortedByDescending { it.fresh }
    }
}
