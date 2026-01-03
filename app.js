const state = {
  data: null,
  pages: [],
  sections: [],
  currentIndex: 0,
  query: "",
  fontSize: 1.05,
  tocButtons: []
};

const elements = {
  bookTitle: document.getElementById("book-title"),
  tocList: document.getElementById("toc-list"),
  tocMeta: document.getElementById("toc-meta"),
  sectionTitle: document.getElementById("section-title"),
  pageIndicator: document.getElementById("page-indicator"),
  pageContent: document.getElementById("page-content"),
  pageCount: document.getElementById("page-count"),
  matchCount: document.getElementById("match-count"),
  prevPage: document.getElementById("prev-page"),
  nextPage: document.getElementById("next-page"),
  progressBar: document.getElementById("progress-bar"),
  searchInput: document.getElementById("search-input"),
  clearSearch: document.getElementById("clear-search"),
  fontDown: document.getElementById("font-down"),
  fontUp: document.getElementById("font-up"),
  fileLoader: document.getElementById("file-loader"),
  fileInput: document.getElementById("file-input"),
  fileStatus: document.getElementById("file-status")
};

const clamp = (value, min, max) => Math.min(Math.max(value, min), max);

const escapeHtml = (value) =>
  value
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/\"/g, "&quot;")
    .replace(/'/g, "&#39;");

const escapeRegExp = (value) => value.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");

const highlightText = (text, query) => {
  const safe = escapeHtml(text);
  if (!query) {
    return safe.replace(/\n/g, "<br>");
  }

  const matcher = new RegExp(escapeRegExp(query), "gi");
  const withMarks = safe.replace(matcher, (match) => `<mark>${match}</mark>`);
  return withMarks.replace(/\n/g, "<br>");
};

const buildPages = (data) => {
  const pages = [];
  const sections = data.sections || [];

  sections.forEach((section, sectionIndex) => {
    let currentPage = null;

    section.content.forEach((item) => {
      if (item.type === "page_break") {
        if (currentPage) {
          pages.push(currentPage);
        }
        currentPage = {
          pageNumber: item.pageNumber,
          sectionIndex,
          sectionHeading: section.heading || "Untitled",
          blocks: []
        };
        return;
      }

      if (item.type === "paragraph") {
        if (!currentPage) {
          currentPage = {
            pageNumber: null,
            sectionIndex,
            sectionHeading: section.heading || "Untitled",
            blocks: []
          };
        }
        currentPage.blocks.push(item);
      }
    });

    if (currentPage) {
      pages.push(currentPage);
    }
  });

  return { pages, sections };
};

const setFontSize = (value) => {
  state.fontSize = clamp(value, 0.85, 1.4);
  document.documentElement.style.setProperty(
    "--reader-font-size",
    `${state.fontSize}rem`
  );
};

const updateTocActive = (sectionIndex) => {
  state.tocButtons.forEach((button) => {
    const isActive = Number(button.dataset.sectionIndex) === sectionIndex;
    button.classList.toggle("active", isActive);
  });
};

const renderPage = () => {
  const page = state.pages[state.currentIndex];
  if (!page) {
    elements.pageContent.innerHTML = "<p>Page not found.</p>";
    return;
  }

  elements.sectionTitle.textContent = page.sectionHeading;
  elements.pageIndicator.textContent = page.pageNumber
    ? `Page ${page.pageNumber}`
    : "Page --";

  const totalPages = state.pages.length;
  elements.pageCount.textContent = `${state.currentIndex + 1} / ${totalPages}`;
  elements.prevPage.disabled = state.currentIndex === 0;
  elements.nextPage.disabled = state.currentIndex === totalPages - 1;
  elements.progressBar.style.width = `${((state.currentIndex + 1) / totalPages) * 100}%`;
  updateTocActive(page.sectionIndex);

  const query = state.query.trim();
  let matches = 0;

  const fragments = page.blocks.map((block) => {
    const text = block.text || "";
    if (query) {
      const count = (text.match(new RegExp(escapeRegExp(query), "gi")) || []).length;
      matches += count;
    }
    return `<p>${highlightText(text, query)}</p>`;
  });

  elements.pageContent.classList.remove("fade");
  elements.pageContent.innerHTML = fragments.join("") || "<p>No content.</p>";
  void elements.pageContent.offsetHeight;
  elements.pageContent.classList.add("fade");

  elements.matchCount.textContent = query
    ? `${matches} match${matches === 1 ? "" : "es"} on page`
    : "";
};

const goToPage = (index) => {
  const target = clamp(index, 0, state.pages.length - 1);
  state.currentIndex = target;
  renderPage();
};

const buildToc = () => {
  elements.tocList.innerHTML = "";
  state.tocButtons = [];

  state.sections.forEach((section, sectionIndex) => {
    const firstPageIndex = state.pages.findIndex(
      (page) => page.sectionIndex === sectionIndex
    );

    const button = document.createElement("button");
    button.type = "button";
    button.className = "toc-item";
    button.dataset.sectionIndex = sectionIndex;
    button.dataset.pageIndex = firstPageIndex;
    button.innerHTML = `
      <strong>${escapeHtml(section.heading || "Untitled")}</strong>
      <span>Starts at page ${
        firstPageIndex >= 0 ? state.pages[firstPageIndex].pageNumber : "--"
      }</span>
    `;

    button.addEventListener("click", () => {
      if (firstPageIndex >= 0) {
        goToPage(firstPageIndex);
      }
    });

    elements.tocList.appendChild(button);
    state.tocButtons.push(button);
  });

  elements.tocMeta.textContent = `${state.sections.length} sections | ${state.pages.length} pages`;
};

const showFileLoader = (message) => {
  elements.fileLoader.hidden = false;
  elements.fileStatus.textContent = message || "";
};

const hideFileLoader = () => {
  elements.fileLoader.hidden = true;
  elements.fileStatus.textContent = "";
};

const loadBook = (data) => {
  if (!data || !Array.isArray(data.sections)) {
    throw new Error("JSON format is missing sections.");
  }

  const built = buildPages(data);
  if (!built.pages.length) {
    throw new Error("No pages found in this file.");
  }

  state.data = data;
  state.pages = built.pages;
  state.sections = built.sections;
  state.currentIndex = 0;
  state.query = "";
  elements.searchInput.value = "";
  elements.bookTitle.textContent = data.title || "Big Book Reader";
  buildToc();
  hideFileLoader();
  goToPage(0);
};

const readFileText = (file) =>
  new Promise((resolve, reject) => {
    const reader = new FileReader();
    reader.onload = () => resolve(reader.result);
    reader.onerror = () => reject(new Error("Unable to read file."));
    reader.readAsText(file);
  });

const bindEvents = () => {
  elements.prevPage.addEventListener("click", () => goToPage(state.currentIndex - 1));
  elements.nextPage.addEventListener("click", () => goToPage(state.currentIndex + 1));

  elements.searchInput.addEventListener("input", (event) => {
    state.query = event.target.value;
    renderPage();
  });

  elements.clearSearch.addEventListener("click", () => {
    state.query = "";
    elements.searchInput.value = "";
    renderPage();
  });

  elements.fontDown.addEventListener("click", () => setFontSize(state.fontSize - 0.1));
  elements.fontUp.addEventListener("click", () => setFontSize(state.fontSize + 0.1));

  elements.fileInput.addEventListener("change", async (event) => {
    const file = event.target.files && event.target.files[0];
    if (!file) {
      return;
    }

    elements.fileStatus.textContent = `Loading ${file.name}...`;

    try {
      const text = await readFileText(file);
      const data = JSON.parse(text);
      loadBook(data);
    } catch (error) {
      showError("Could not read that JSON file.");
      showFileLoader("Select a valid JSON file.");
    }
  });

  window.addEventListener("keydown", (event) => {
    const tag = document.activeElement?.tagName || "";
    if (tag === "INPUT" || tag === "TEXTAREA") {
      return;
    }

    if (event.key === "ArrowLeft") {
      goToPage(state.currentIndex - 1);
    }
    if (event.key === "ArrowRight") {
      goToPage(state.currentIndex + 1);
    }
  });
};

const showError = (message) => {
  elements.pageContent.innerHTML = `<p>${escapeHtml(message)}</p>`;
  elements.tocMeta.textContent = "Unable to load";
};

const init = async () => {
  setFontSize(state.fontSize);
  bindEvents();

  try {
    const response = await fetch("AA-Big-Book-4th-edition_paged.json");
    if (!response.ok) {
      throw new Error("Failed to load book data.");
    }
    const data = await response.json();
    loadBook(data);
  } catch (error) {
    showError(
      "Could not load the JSON file. Run this page with a local server, or choose the JSON from disk below."
    );
    showFileLoader("Waiting for file selection.");
  }
};

init();