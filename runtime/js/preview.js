document.querySelectorAll('.markdown-body pre').forEach(function(el) {
    var code = el.querySelector('code');
    if (code && code.className && code.className.match(/language-/)) {
        el.classList.add('match-braces');
    }
});

async function renderMermaid() {
    if (typeof window.mermaid === 'undefined') {
        return;
    }
    var blocks = document.querySelectorAll('.markdown-body pre > code.language-mermaid');
    if (!blocks.length) {
        return;
    }
    // flowchart.htmlLabels=false：标签改用 SVG <text>/<tspan> 渲染。
    // 默认的 htmlLabels=true 会把标签放进 foreignObject 内的 HTML，而 Mermaid 在
    // body 下完成测量（line-height 继承 normalize 的 1.15），SVG 插入 .markdown-body
    // 后行高变为 1.5，文字高于 foreignObject 的固定高度且被 overflow:hidden 裁掉，
    // 表现为节点框最下面一行文字被遮盖。
    window.mermaid.initialize({
        startOnLoad: false,
        securityLevel: 'loose',
        theme: 'default',
        flowchart: { htmlLabels: false }
    });
    var jobs = [];
    Array.prototype.forEach.call(blocks, function(code, index) {
        var pre = code.parentNode;
        var source = code.textContent;
        var id = 'mermaid-diagram-' + index;
        jobs.push(
            window.mermaid.render(id, source).then(function(result) {
                var container = document.createElement('div');
                container.className = 'mermaid-diagram';
                container.innerHTML = result.svg;
                pre.parentNode.replaceChild(container, pre);
            }).catch(function() {
                pre.classList.add('mermaid-error');
            })
        );
    });
    await Promise.all(jobs);
}

(async function() {
    try {
        await renderMermaid();
    } catch (e) {
        /* Mermaid 渲染失败不得阻断后续 Prism / KaTeX，原始代码块文本保留可见 */
    }
    Prism.highlightAll();
    document.querySelectorAll('.markdown-body pre code').forEach(
        function(el) { el.style.visibility = 'visible'; }
    );
    renderMathInElement(document.querySelector('.markdown-body'), {
        delimiters: [
            {left: "$$", right: "$$", display: true},
            {left: "$", right: "$", display: false},
            {left: "\\(", right: "\\)", display: false},
            {left: "\\[", right: "\\]", display: true}
        ],
        throwOnError: false
    });
})();