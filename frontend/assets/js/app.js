// =========================================
// PYROALERT - FRONTEND APPLICATION
// =========================================

document.addEventListener("DOMContentLoaded", () => {
    console.log("Starting PyroAlert Dashboard...");

    // Initialize sidebar navigation
    initializeSidebarNavigation();

    // Initialize dashboard interface and chart
    if (typeof window.initializeDashboard === "function") {
        window.initializeDashboard();
    }

    // Connect to the Node.js backend
    if (typeof window.connectToBackend === "function") {
        window.connectToBackend();
    }

    console.log("PyroAlert Dashboard initialization complete.");
});

// =========================================
// SIDEBAR NAVIGATION & SCROLLSPY
// =========================================

function initializeSidebarNavigation() {
    const navLinks = document.querySelectorAll(
        ".sidebar-nav .nav-link"
    );

    const sections = Array.from(navLinks)
        .map(link => document.getElementById(
            link.getAttribute("href").substring(1)
        ))
        .filter(Boolean);

    const scrollOffset = 120;

    // Update active navigation link
    function setActiveNav(sectionId) {
        navLinks.forEach(link => {
            const isActive =
                link.getAttribute("href") === `#${sectionId}`;

            link.classList.toggle("active", isActive);

            if (isActive) {
                link.setAttribute("aria-current", "location");
            } else {
                link.removeAttribute("aria-current");
            }
        });
    }

    // Handle manual scrolling
    function handleScroll() {
        if (!sections.length) return;

        let currentSection = sections[0].id;

        sections.forEach(section => {
            const sectionTop = section.getBoundingClientRect().top;

            if (sectionTop <= scrollOffset) {
                currentSection = section.id;
            }
        });

        // Activate the last section at the bottom of the page
        const atBottom =
            window.scrollY + window.innerHeight >=
            document.documentElement.scrollHeight - 5;

        if (atBottom) {
            currentSection = sections[sections.length - 1].id;
        }

        setActiveNav(currentSection);
    }

    // Handle sidebar navigation clicks
    navLinks.forEach(link => {
        link.addEventListener("click", () => {
            const sectionId = link.getAttribute("href").substring(1);

            setActiveNav(sectionId);
        });
    });

    // Detect scrolling
    window.addEventListener("scroll", handleScroll, {
        passive: true
    });

    // Detect window resizing
    window.addEventListener("resize", handleScroll);

    // Detect browser navigation
    window.addEventListener("hashchange", handleScroll);

    // Set initial active section
    handleScroll();

    console.log("Sidebar ScrollSpy initialized.");
}