package software.froment.superadmin;

import static java.nio.charset.StandardCharsets.UTF_8;

final class Dictation {
    // A replacement activity can receive the previous activity's result.
    private static int nextRequest;
    final int request = ++nextRequest;
    final long editor;
    private final String original;
    private final long limit;
    private String speech;
    private boolean returned;
    private boolean consumed;

    Dictation(long editor, String original, long limit) {
        this.editor = editor;
        this.original = original;
        this.limit = limit;
    }

    boolean receive(int code, boolean success, String text) {
        if (returned || code != request) return false;
        returned = true;
        if (success && text != null) speech = text.trim();
        return true;
    }

    String append(long current, String draft, boolean active) {
        if (!returned || consumed) return null;
        consumed = true;
        if (!active || editor != current || !original.equals(draft) || speech == null ||
                speech.isEmpty() || speech.indexOf('\0') >= 0) return null;
        String suffix = draft.isEmpty() || Character.isWhitespace(draft.charAt(draft.length() - 1))
            ? speech : " " + speech;
        return (draft + suffix).getBytes(UTF_8).length <= limit ? suffix : null;
    }
}
