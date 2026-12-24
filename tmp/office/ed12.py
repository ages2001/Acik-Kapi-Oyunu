R='/tmp/office/wp2/b/'
def edit(f,pairs):
    s=open(R+f).read()
    for a,b in pairs:
        assert s.count(a)==1,(f,s.count(a),a[:60]); s=s.replace(a,b)
    open(R+f,'w').write(s)
edit('editor.c',[('''      ME_Cursor start;
      ME_SetCursorToStart(editor, &start);
      ME_SetCharFormat(editor, &start, NULL, &fmt);
    }
    ME_SetDefaultCharFormat(editor, &fmt);

    ME_CommitUndo(editor);
    editor_mark_rewrap_all( editor );
    ME_WrapMarkedParagraphs(editor);
    ME_UpdateScrollBar(editor);
    if (bRepaint)
''','''      ME_Cursor start;
      ME_UndoMode mode = editor->nUndoMode;
      /* RetroExtender: not a step the user could undo.  With one, EM_SETTEXTMODE
         was refused after it, and what the program set for its plain text (a bold
         first line in Office's error reporter) stayed without effect. */
      editor->nUndoMode = umIgnore;
      ME_SetCursorToStart(editor, &start);
      ME_SetCharFormat(editor, &start, NULL, &fmt);
      editor->nUndoMode = mode;
    }
    ME_SetDefaultCharFormat(editor, &fmt);

    ME_CommitUndo(editor);
    editor_mark_rewrap_all( editor );
    ME_WrapMarkedParagraphs(editor);
    ME_UpdateScrollBar(editor);
    if (bRepaint)
''')])
edit('richole.c',[('''    hr = LoadRegTypeLib(&LIBID_tom, 1, 0, LOCALE_SYSTEM_DEFAULT, &tl);
    if (FAILED(hr)) {
''','''    hr = LoadRegTypeLib(&LIBID_tom, 1, 0, LOCALE_SYSTEM_DEFAULT, &tl);
    if (FAILED(hr)) {
        /* RetroExtender: nobody registers it; this DLL has it */
        extern HINSTANCE dll_instance;
        WCHAR name[MAX_PATH];
        if (GetModuleFileNameW(dll_instance, name, ARRAY_SIZE(name))) hr = LoadTypeLibEx(name, REGKIND_NONE, &tl);
    }
    if (FAILED(hr)) {
''')])
edit('txthost.c',[('''    unsigned int defer_release : 1;
    PARAFORMAT2 para_fmt;
''','''    unsigned int defer_release : 1;
    unsigned int own_margins : 2; /* RetroExtender: EM_SETMARGINS set the left (1), right (2) one */
    int margins[2];
    PARAFORMAT2 para_fmt;
'''),('''    texthost->use_set_rect = 0;
    SetRectEmpty( &texthost->set_rect );
''','''    texthost->use_set_rect = 0;
    texthost->own_margins = 0;
    texthost->margins[0] = texthost->margins[1] = 0;
    SetRectEmpty( &texthost->set_rect );
'''),('''        if (host->client_edge) rect->top += 1;
        InflateRect( rect, -1, 0 );
''','''        if (host->client_edge) rect->top += 1;
        rect->left += host->own_margins & EC_LEFTMARGIN ? host->margins[0] : 1;
        rect->right -= host->own_margins & EC_RIGHTMARGIN ? host->margins[1] : 1;
'''),('''    case WM_SETTEXT:
    {
        char *textA = (char *)lparam;
''','''    case EM_SETMARGINS:
    {
        /* RetroExtender: they take the place of the one pixel left free else.
           (By the font, EC_USEFONTINFO, that pixel stays.) */
        int i, width[2] = { LOWORD(lparam), HIWORD(lparam) };

        if (wparam == EC_USEFONTINFO) host->own_margins = 0;
        else for (i = 0; i < 2; i++)
        {
            if (!(wparam & (EC_LEFTMARGIN << i))) continue;
            if (width[i] == EC_USEFONTINFO) host->own_margins &= ~(EC_LEFTMARGIN << i);
            else { host->margins[i] = width[i]; host->own_margins |= EC_LEFTMARGIN << i; }
        }
        ITextServices_OnTxPropertyBitsChange( host->text_srv, TXTBIT_CLIENTRECTCHANGE, 0 );
        break;
    }
    case WM_SETTEXT:
    {
        char *textA = (char *)lparam;
''')])
