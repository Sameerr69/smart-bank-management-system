import { useEffect } from "react";

// The dashboard is plain HTML/CSS/JS and is also the exact frontend delivered
// for the C++ project in SmartBank/frontend/. Everything is imported as raw
// text so the whole working dashboard ends up inside the single built index.html.
import dashboardHtml from "../SmartBank/frontend/index.html?raw";
import dashboardScript from "../SmartBank/frontend/script.js?raw";
import "../SmartBank/frontend/style.css";

// Everything inside <body> of the dashboard page, without its own <script> tag.
const bodyMarkup = dashboardHtml
  .replace(/^[\s\S]*?<body[^>]*>/i, "")
  .replace(/<\/body>[\s\S]*$/i, "")
  .replace(/<script[\s\S]*?<\/script>/gi, "");

export default function App() {
  useEffect(() => {
    // The markup above is already committed when this effect runs, so the
    // dashboard finds its #nav/#page elements. Run it exactly once, even if
    // React StrictMode mounts the effect twice in development.
    const flag = "__smartbankDashboardStarted";
    const globalWindow = window as unknown as Record<string, unknown>;
    if (globalWindow[flag]) return;
    globalWindow[flag] = true;

    const script = document.createElement("script");
    script.textContent = dashboardScript;
    document.body.appendChild(script);
  }, []);

  return <div dangerouslySetInnerHTML={{ __html: bodyMarkup }} />;
}
