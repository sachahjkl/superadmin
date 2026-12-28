package software.froment.superadmin;

import static java.nio.charset.StandardCharsets.UTF_8;

public final class OfficeActivityTest {
    private static void check(boolean condition) {
        if (!condition) throw new AssertionError();
    }

    public static void main(String[] args) {
        Dictation speech = new Dictation(7, "hello", 10);
        check(!speech.receive(speech.request + 1, true, "old"));
        check(speech.receive(speech.request, true, " 🌍 "));
        check(!speech.receive(speech.request, true, "duplicate"));
        check(" 🌍".equals(speech.append(7, "hello", true)));
        check(speech.append(7, "hello", true) == null);

        Dictation cancelled = new Dictation(7, "hello", 10);
        check(!cancelled.receive(speech.request, true, "late"));
        check(cancelled.receive(cancelled.request, false, "ok"));
        check(cancelled.append(7, "hello", true) == null);
        check(received(null).append(7, "hello", true) == null);
        check(received(" ").append(7, "hello", true) == null);
        check(received("🌍!").append(7, "hello", true) == null);
        check(received("ok").append(8, "hello", true) == null);
        check(received("ok").append(7, "new", true) == null);
        check(received("ok").append(7, "hello", false) == null);

        Launcher.Launch online = new Launcher.Launch(1, "https://example.invalid", "fixture", true);
        Launcher.Launch training = new Launcher.Launch(2, "", "", false);
        check(online.remember && !training.remember);
        Launcher.Launch blank = new Launcher.Launch(3, "http://workhorse:4096", "", true);
        check(blank.remember && blank.password.isEmpty());
        check(Launcher.Launch.restore(blank, 1) == null);
        check(Launcher.Launch.restore(online, 1) == online);
        check(Launcher.Launch.restore(training, 2) == training);
        check(Launcher.Launch.restore(training, 1) == null);
        check(Launcher.Launch.restore(null, 1) == null);

        String text = "é🌍";
        online.remember(text);
        check(training.takeDraft() == null);
        check(text.equals(Launcher.Launch.restore(online, 1).takeDraft()));
        check(online.takeDraft() == null);

        int bytes = text.getBytes(UTF_8).length;
        check(bytes == 6);
        check(Launcher.PrivateField.byteWarning(bytes, 6) == null);
        check(Launcher.PrivateField.byteWarning(bytes, 5) != null);
        check(Launcher.PrivateField.byteWarning(0, 0) == null);
        System.out.println("OfficeActivity checks passed");
    }

    private static Dictation received(String text) {
        Dictation attempt = new Dictation(7, "hello", 10);
        check(attempt.receive(attempt.request, true, text));
        return attempt;
    }
}
