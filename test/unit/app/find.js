.pragma library

/// Everything below \a root for which \a test holds, popups and handlers too.
function all(root, test) {
    const seen = new Set();
    const found = [];
    const visit = object => {
        if (!object || seen.has(object))
            return;
        seen.add(object);
        if (test(object))
            found.push(object);
        for (const list of [object.data, object.children, object.contentData]) {
            for (let i = 0; i < (list ? list.length : 0); ++i)
                visit(list[i]);
        }
    };
    visit(root);
    return found;
}

/// The button that says \a text; null if there is none.
function button(root, text) {
    return all(root, each => each.text === text && each.clicked !== undefined)[0] ?? null;
}

/// The setting or figure named \a label; null if there is none.
function labelled(root, label) {
    return all(root, each => each.label === label && each.help !== undefined)[0] ?? null;
}

/// The help that shows now.
function shownTips(root) {
    return all(root, each => each.spot !== undefined && each.opened);
}
