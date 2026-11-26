// SPDX-FileCopyrightText: 2026 Musab and the GlassTube contributors
// SPDX-License-Identifier: MIT

package com.liskovsoft.youtubeapi.browse.v2

import com.liskovsoft.googlecommon.common.helpers.RetrofitHelper
import com.liskovsoft.googlecommon.common.models.gen.*
import com.liskovsoft.mediaserviceinterfaces.data.MediaItem
import com.liskovsoft.youtubeapi.browse.v2.gen.*
import com.liskovsoft.youtubeapi.common.helpers.AppClient
import com.liskovsoft.youtubeapi.common.models.impl.mediaitem.ShortsMediaItem
import java.util.concurrent.Callable
import java.util.concurrent.ExecutorCompletionService
import java.util.concurrent.Executors

/**
 * The Shorts feed, with the details of all items asked for at once. Upstream asks for one after another, which takes
 * several seconds. Each Short is handed over as soon as it is known, in the feed's order.
 */
object ShortsFeed {
    private val api by lazy { RetrofitHelper.create(BrowseApi::class.java) }
    private val pool = Executors.newFixedThreadPool(6) { r -> Thread(r).apply { isDaemon = true } }

    /** Returns the token of the next page. */
    fun load(token: String?, found: (MediaItem) -> Unit): String? {
        var next = token
        if (next == null) {
            val first = RetrofitHelper.get(api.getReelResult(BrowseApiHelper.getReelQuery()), false) ?: throw IllegalStateException("No Shorts")
            runCatching { ShortsMediaItem(null, first) }.getOrNull()?.takeIf { it.videoId != null }?.let(found)
            next = first.getContinuationToken()
        }
        val page = RetrofitHelper.get(api.getReelContinuationResult(BrowseApiHelper.getReelContinuationQuery(AppClient.WEB, next ?: return null)), false) ?: return null
        val work = (page.getItems() ?: emptyList()).filterNotNull().filter { it.videoId != null && it.params != null }.map { e ->
            pool.submit(Callable {
                RetrofitHelper.get(api.getReelResult(BrowseApiHelper.getReelDetailsQuery(AppClient.WEB, e.videoId!!, e.params!!)), false)?.let { ShortsMediaItem(e, it) }
            })
        }
        for (w in work) runCatching { w.get() }.getOrNull()?.let(found)
        return page.getContinuationToken()
    }
}
