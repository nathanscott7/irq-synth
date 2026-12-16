(() => {
  const THEME_KEY = 'irq-synth-theme';
  const saved = localStorage.getItem(THEME_KEY);
  if (saved === 'light') {
    document.documentElement.classList.add('light');
  }

  function isBitLoomPage() {
    return /bitloom/i.test(window.location.pathname);
  }

  function mountStudioNav() {
    const bitloom = isBitLoomPage();
    const nav = document.createElement('nav');
    nav.className = 'studio-topbar sticky top-0 z-40 w-full';
    nav.setAttribute('aria-label', 'Instrument Suite Navigation');

    nav.innerHTML = `
      <div class="max-w-7xl mx-auto px-3 sm:px-5 h-11 flex items-center justify-between gap-2 text-xs">
        <div class="flex items-center gap-2 min-w-0">
          <a href="/" class="inline-flex items-center gap-1.5 font-mono font-bold text-sm text-[var(--foreground)] no-underline shrink-0">
            <svg width="18" height="18" viewBox="0 0 24 24" fill="none" aria-hidden="true">
              <rect x="2" y="2" width="20" height="20" rx="5" stroke="var(--primary)" stroke-width="2"/>
              <path d="M5 13h3l2-6 4 10 2-4h3" stroke="var(--primary)" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>
            </svg>
            <span>IRQ SUITE</span>
          </a>
          <div class="inline-flex items-center gap-1 bg-[var(--background)] border border-[var(--border)] rounded-lg p-0.5 overflow-x-auto no-scrollbar">
            <a href="/" class="studio-nav-pill px-2.5 py-1 rounded-md font-medium no-underline whitespace-nowrap ${!bitloom ? 'is-active' : 'text-[var(--muted-foreground)] hover:text-[var(--foreground)]'}">
              IRQ · 11-Engine Synth
            </a>
            <a href="/bitloom" class="studio-nav-pill px-2.5 py-1 rounded-md font-medium no-underline whitespace-nowrap ${bitloom ? 'is-active' : 'text-[var(--muted-foreground)] hover:text-[var(--foreground)]'}">
              BitLoom · 4-Ch Bytebeat A/V
            </a>
          </div>
        </div>

        <div class="flex items-center gap-2 shrink-0">
          <button id="suiteThemeBtn" type="button" class="px-2.5 py-1 rounded-md font-medium bg-[var(--secondary)] text-[var(--secondary-foreground)] border border-[var(--border)] hover:opacity-90 cursor-pointer transition" title="Toggle Dark / Light Theme">
            ${document.documentElement.classList.contains('light') ? 'Dark' : 'Light'}
          </button>
          <a href="https://github.com/nathanscott7/irq-synth" target="_blank" rel="noopener noreferrer" class="px-2.5 py-1 rounded-md font-medium bg-[var(--background)] text-[var(--muted-foreground)] border border-[var(--border)] hover:text-[var(--foreground)] no-underline transition hidden sm:inline-block">
            GitHub
          </a>
        </div>
      </div>
    `;

    document.body.prepend(nav);

    const btn = document.getElementById('suiteThemeBtn');
    btn.addEventListener('click', () => {
      const isLight = document.documentElement.classList.toggle('light');
      localStorage.setItem(THEME_KEY, isLight ? 'light' : 'dark');
      btn.textContent = isLight ? 'Dark' : 'Light';
      window.dispatchEvent(new Event('themechange'));
    });
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', mountStudioNav);
  } else {
    mountStudioNav();
  }
})();
