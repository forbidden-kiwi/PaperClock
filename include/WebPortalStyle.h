#pragma once

// Shared <head> for the setup portal and the update page. Dark cards
// and amber pills, in the same family as the PrintSphere web config,
// sized for a phone rather than a wide dashboard.
constexpr const char *kWebPortalHead =
    "<meta charset='utf-8'>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<style>"
    ":root{--bg:#0b1015;--panel:#121a23;--line:#263548;--text:#eef4fb;--muted:#99a9bb;--accent:#f0a64b;}"
    "*{box-sizing:border-box}"
    "body{margin:0;background:#0b1015;color:var(--text);"
    "font-family:'Segoe UI',system-ui,sans-serif;padding:24px}"
    "main.card{max-width:480px;margin:0 auto;background:var(--panel);border:1px solid var(--line);"
    "border-radius:24px;padding:22px}"
    "h3{margin:0 0 16px;font-size:22px;font-weight:700}"
    "p,label{color:var(--muted);line-height:1.5}"
    "label{display:block;margin:0 0 8px;font-size:14px;font-weight:600;color:#d5e1ed}"
    "ul{list-style:none;margin:0 0 16px;padding:0}"
    "li{display:flex;align-items:center;justify-content:space-between;gap:8px;"
    "padding:12px 0;border-bottom:1px solid var(--line)}"
    "input,select{width:100%;padding:13px 14px;margin:0 0 12px;border-radius:14px;"
    "border:1px solid var(--line);background:#0f1721;color:var(--text);font:inherit}"
    "input[type=file]{padding:10px 0}"
    "button,input[type=submit]{border:none;border-radius:999px;padding:13px 18px;font-weight:700;"
    "cursor:pointer;background:linear-gradient(135deg,#f0a64b,#ffd07a);color:#1b1203}"
    "button[type=button]{background:#203044;color:var(--text);border:1px solid #34506e;padding:8px 14px}"
    "button:disabled,input[type=submit]:disabled{opacity:.6}"
    "a{color:var(--accent);font-weight:600}"
    ".row{display:flex;gap:8px;flex-wrap:wrap;margin:8px 0 12px}"
    ".bar{height:8px;border-radius:6px;background:#0f1721;border:1px solid var(--line);overflow:hidden}"
    ".bar>div{height:100%;width:0;background:var(--accent)}"
    ".micro{font-size:13px;color:var(--muted)}"
    "</style>";
