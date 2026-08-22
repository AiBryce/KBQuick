document.querySelectorAll('.markdown-body pre').forEach(function(el) {
    var code = el.querySelector('code');
    if (code && code.className && code.className.match(/language-/)) {
        el.classList.add('match-braces');
    }
});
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
