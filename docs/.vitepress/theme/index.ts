import { h, nextTick, onMounted, onUnmounted } from 'vue'
import DefaultTheme from 'vitepress/theme'
import './style.css'

const AutoNextLayout = {
  setup() {
    let advanceTimer = 0
    let scrollPoll = 0
    let userHasScrolled = false
    let nextHref: string | undefined
    let footer: Element | null = null
    let footerObserver: IntersectionObserver | undefined

    const stopWatching = () => {
      window.clearTimeout(advanceTimer)
      advanceTimer = 0
      nextHref = undefined
      footer = null
      footerObserver?.disconnect()
      footerObserver = undefined
    }

    const tryAdvance = () => {
      if (!userHasScrolled || !nextHref || !footer) return
      const scrollTop = Math.max(window.scrollY, document.documentElement.scrollTop, document.body.scrollTop)
      const viewportBottom = scrollTop + window.innerHeight
      const documentBottom = Math.max(document.documentElement.scrollHeight, document.body.scrollHeight)
      if (documentBottom - viewportBottom > 80) {
        window.clearTimeout(advanceTimer)
        advanceTimer = 0
        return
      }
      if (advanceTimer) return

      advanceTimer = window.setTimeout(() => {
        advanceTimer = 0
        const currentTop = Math.max(window.scrollY, document.documentElement.scrollTop, document.body.scrollTop)
        const currentBottom = currentTop + window.innerHeight
        const currentDocumentBottom = Math.max(document.documentElement.scrollHeight, document.body.scrollHeight)
        if (nextHref && userHasScrolled && currentDocumentBottom - currentBottom <= 80) {
          const next = footer?.querySelector<HTMLAnchorElement>('.pager-link.next')
          if (next) window.location.assign(next.href)
        }
      }, 700)
    }

    const onScroll = () => {
      userHasScrolled = true
      tryAdvance()
    }

    const onWheel = () => {
      userHasScrolled = true
      tryAdvance()
    }

    const pollScrollPosition = () => {
      if (window.scrollY > 0 || document.documentElement.scrollTop > 0 || document.body.scrollTop > 0) {
        userHasScrolled = true
      }
      tryAdvance()
    }

    const startWatching = async () => {
      stopWatching()
      userHasScrolled = false
      await nextTick()
      requestAnimationFrame(() => {
        footer = document.querySelector('.VPDocFooter')
        const next = footer?.querySelector<HTMLAnchorElement>('.pager-link.next')
        if (next) nextHref = next.getAttribute('href') ?? undefined
        if (footer) {
          footerObserver = new IntersectionObserver(() => tryAdvance())
          footerObserver.observe(footer)
        }
      })
    }

    onMounted(() => {
      document.addEventListener('scroll', onScroll, { capture: true, passive: true })
      document.addEventListener('wheel', onWheel, { capture: true, passive: true })
      scrollPoll = window.setInterval(pollScrollPosition, 250)
      void startWatching()
      router.onAfterRouteChanged = () => {
        void startWatching()
      }
    })

    onUnmounted(() => {
      document.removeEventListener('scroll', onScroll, true)
      document.removeEventListener('wheel', onWheel, true)
      window.clearInterval(scrollPoll)
      stopWatching()
    })

    return () => h(DefaultTheme.Layout)
  }
}

export default {
  ...DefaultTheme,
  Layout: AutoNextLayout
}
