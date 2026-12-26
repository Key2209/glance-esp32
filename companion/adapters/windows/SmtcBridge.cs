using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using Windows.Foundation;
using Windows.Media.Control;
using Windows.Storage.Streams;
using Session = Windows.Media.Control.GlobalSystemMediaTransportControlsSession;
using Manager = Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager;
using Status = Windows.Media.Control.GlobalSystemMediaTransportControlsSessionPlaybackStatus;

internal static class SmtcBridge
{
    const int MaxCover = 2 * 1024 * 1024;
    static readonly JavaScriptSerializer Json = new JavaScriptSerializer { MaxJsonLength = 4 * 1024 * 1024 };
    static Manager manager;
    static Session current;
    static string sessionId = "";
    static string cacheTitle, cacheArtist, cacheAlbum;
    static string coverKey = "", cover = "";
    static DateTime retryCover;
    static readonly bool qqOnly = Environment.GetEnvironmentVariable("GLANCE_QQ_ONLY") == "1";
    static bool preferQQ;
    static int lastStatus = -1;
    static bool listening;

    static void PlaybackChanged(Session sender, PlaybackInfoChangedEventArgs args)
    {
        try {
            if (!Object.ReferenceEquals(sender, current)) return;
            var info = sender.GetPlaybackInfo();
            int status = info == null ? -1 : (int)info.PlaybackStatus;
            if (Interlocked.Exchange(ref lastStatus, status) != status) Console.Error.WriteLine("GLANCE_CHANGED");
        } catch (Exception) {}
    }

    static void MediaChanged(Session sender, MediaPropertiesChangedEventArgs args)
    {
        try {
            if (Object.ReferenceEquals(sender, current)) Console.Error.WriteLine("GLANCE_CHANGED");
        } catch (IOException) {}
    }

    static void Watch(Session selected)
    {
        try {
            if (current != null) {
                current.PlaybackInfoChanged -= PlaybackChanged;
                current.MediaPropertiesChanged -= MediaChanged;
            }
        } catch (Exception) {}
        current = selected;
        listening = false;
        lastStatus = -1;
        if (selected == null) return;
        try {
            selected.PlaybackInfoChanged += PlaybackChanged;
            selected.MediaPropertiesChanged += MediaChanged;
            listening = true;
        } catch (Exception) {}
    }

    public sealed class Request
    {
        public string op { get; set; }
        public bool preferQQ { get; set; }
        public bool? wasPlaying { get; set; }
        public bool windowVerified { get; set; }
        public string knownCover { get; set; }
        public string session { get; set; }
        public string title { get; set; }
        public string artist { get; set; }
        public int? value { get; set; }
    }

    static object Result(string code)
    {
        return new { code = code };
    }

    static T Wait<T>(IAsyncOperation<T> operation, int timeout)
    {
        var clock = Stopwatch.StartNew();
        try {
            while (operation.Status == AsyncStatus.Started) {
                if (clock.ElapsedMilliseconds >= timeout) {
                    operation.Cancel();
                    throw new TimeoutException();
                }
                Thread.Sleep(5);
            }
            return operation.GetResults();
        } finally {
            operation.Close();
        }
    }

    static bool IsQQ(Session session)
    {
        return session != null &&
               (String.Equals(session.SourceAppUserModelId, "QQMusic.exe", StringComparison.OrdinalIgnoreCase) ||
                String.Equals(session.SourceAppUserModelId, "Tencent.QQMusic", StringComparison.OrdinalIgnoreCase));
    }

    static Session Current(bool refresh = false)
    {
        refresh = refresh && IsQQ(current);
        if (manager == null || refresh)
            manager = Wait(Manager.RequestAsync(), 750);
        Session selected = null;
        if (qqOnly || preferQQ) {
            foreach (var candidate in manager.GetSessions()) {
                if (IsQQ(candidate)) {
                    selected = candidate;
                    break;
                }
            }
        }
        if (selected == null && !qqOnly) selected = manager.GetCurrentSession();
        if (!Object.ReferenceEquals(current, selected)) {
            bool rebound = refresh && current != null && selected != null &&
                           String.Equals(selected.SourceAppUserModelId, current.SourceAppUserModelId,
                                         StringComparison.OrdinalIgnoreCase);
            Watch(selected);
            if (!rebound) {
                sessionId = selected == null ? "" : Guid.NewGuid().ToString("N");
                cacheTitle = null;
                coverKey = cover = "";
            }
        }
        return selected;
    }

    static void ReadCover(GlobalSystemMediaTransportControlsSessionMediaProperties media)
    {
        if (cacheTitle != media.Title || cacheArtist != media.Artist || cacheAlbum != media.AlbumTitle) {
            cacheTitle = media.Title;
            cacheArtist = media.Artist;
            cacheAlbum = media.AlbumTitle;
            coverKey = cover = "";
            retryCover = DateTime.MinValue;
        }
        if (coverKey.Length != 0 || DateTime.UtcNow < retryCover) return;
        retryCover = DateTime.UtcNow.AddSeconds(3);
        try {
            var thumb = media.Thumbnail;
            if (thumb == null) return;
            using (var stream = Wait(thumb.OpenReadAsync(), 350)) {
                if (stream.Size == 0 || stream.Size > MaxCover) return;
                uint size = (uint)stream.Size;
                using (var reader = new DataReader(stream.GetInputStreamAt(0))) {
                    if (Wait<uint>(reader.LoadAsync(size), 350) != size) return;
                    var bytes = new byte[size];
                    reader.ReadBytes(bytes);
                    cover = Convert.ToBase64String(bytes);
                    coverKey = Guid.NewGuid().ToString("N");
                }
            }
        } catch (Exception) {
            coverKey = cover = "";
        }
    }

    static bool CanToggle(GlobalSystemMediaTransportControlsSessionPlaybackInfo info)
    {
        var controls = info.Controls;
        return controls.IsPlayPauseToggleEnabled ||
               (info.PlaybackStatus == Status.Playing ? controls.IsPauseEnabled : controls.IsPlayEnabled);
    }

    static object Sample(Request request, Session selected,
                         GlobalSystemMediaTransportControlsSessionMediaProperties media)
    {
        ReadCover(media);
        var info = selected.GetPlaybackInfo();
        var timeline = selected.GetTimelineProperties();
        if (info == null || info.PlaybackStatus == Status.Closed ||
            !Object.ReferenceEquals(selected, Current())) return Result("NO_PLAYER");
        var controls = info.Controls;
        long duration = timeline == null ? 0 : Math.Max(0L, (long)timeline.EndTime.TotalMilliseconds);
        long position = timeline == null ? 0 : Math.Max(0L, (long)timeline.Position.TotalMilliseconds);
        long age = timeline == null ? 0 : (long)(DateTimeOffset.UtcNow - timeline.LastUpdatedTime).TotalMilliseconds;
        double rate = info.PlaybackRate ?? 1.0;
        return new {
            code = "OK", session = sessionId, app = selected.SourceAppUserModelId ?? "", listening = listening,
            title = media.Title.Trim(), artist = (media.Artist ?? "").Trim(), album = (media.AlbumTitle ?? "").Trim(),
            positionMs = position, durationMs = duration, ageMs = age, playing = info.PlaybackStatus == Status.Playing,
            rate = Double.IsNaN(rate) || Double.IsInfinity(rate) ? 1.0 : rate,
            canSeek = controls.IsPlaybackPositionEnabled && duration > 0,
            canToggle = CanToggle(info), canNext = controls.IsNextEnabled,
            canPrevious = controls.IsPreviousEnabled, canStop = controls.IsStopEnabled,
            coverKey = coverKey, cover = request.knownCover == coverKey ? "" : cover
        };
    }

    static bool SameTrack(Request request, GlobalSystemMediaTransportControlsSessionMediaProperties media)
    {
        return media != null && !String.IsNullOrWhiteSpace(media.Title) &&
               media.Title.Trim() == request.title && (media.Artist ?? "").Trim() == request.artist;
    }

    static object Control(Request request, Session selected, Stopwatch deadline)
    {
        var before = selected.GetPlaybackInfo();
        if (before == null || before.PlaybackStatus == Status.Closed) return Result("NO_PLAYER");
        var controls = before.Controls;
        bool playing = before.PlaybackStatus == Status.Playing;
        long target = 0, initial = 0;
        Func<IAsyncOperation<bool>> command;
        switch (request.op) {
            case "TOGGLE":
                if (!request.windowVerified && request.wasPlaying.HasValue && playing != request.wasPlaying.Value &&
                    (before.PlaybackStatus == Status.Playing || before.PlaybackStatus == Status.Paused))
                    return Result("OK");
                if (request.windowVerified && request.wasPlaying.HasValue) playing = request.wasPlaying.Value;
                if (playing && controls.IsPauseEnabled) command = selected.TryPauseAsync;
                else if (!playing && controls.IsPlayEnabled) command = selected.TryPlayAsync;
                else if (controls.IsPlayPauseToggleEnabled) command = selected.TryTogglePlayPauseAsync;
                else return Result("UNSUPPORTED");
                break;
            case "STOP":
                if (!controls.IsStopEnabled || before.PlaybackStatus == Status.Stopped) return Result("UNSUPPORTED");
                command = selected.TryStopAsync;
                break;
            case "NEXT":
                if (!controls.IsNextEnabled) return Result("UNSUPPORTED");
                command = selected.TrySkipNextAsync;
                break;
            case "PREV":
                if (!controls.IsPreviousEnabled) return Result("UNSUPPORTED");
                command = selected.TrySkipPreviousAsync;
                break;
            case "SEEK":
                if (!controls.IsPlaybackPositionEnabled || !request.value.HasValue ||
                    request.value.Value < 0 || request.value.Value > 86400) return Result("UNSUPPORTED");
                var timeline = selected.GetTimelineProperties();
                target = TimeSpan.FromSeconds(request.value.Value).Ticks;
                if (timeline == null || timeline.EndTime.Ticks <= 0 || target > timeline.EndTime.Ticks ||
                    target < timeline.MinSeekTime.Ticks ||
                    (timeline.MaxSeekTime.Ticks > 0 && target > timeline.MaxSeekTime.Ticks)) return Result("UNSUPPORTED");
                initial = timeline.Position.Ticks;
                command = () => selected.TryChangePlaybackPositionAsync(target);
                break;
            default:
                return Result("UNSUPPORTED");
        }
        if (!Object.ReferenceEquals(selected, Current()) || request.session != sessionId) return Result("NO_PLAYER");
        if (deadline.ElapsedMilliseconds >= 1200) return Result("BUSY");
        try {
            if (!Wait(command(), 700)) return Result("UNCONFIRMED");
            var afterCommand = Stopwatch.StartNew();
            bool refreshed = false;
            while (deadline.ElapsedMilliseconds < 2350 &&
                   (request.op != "TOGGLE" || !IsQQ(selected) || afterCommand.ElapsedMilliseconds < 520)) {
                Thread.Sleep(deadline.ElapsedMilliseconds < 350 ? 35 : 100);
                if (!refreshed && afterCommand.ElapsedMilliseconds >= 65) {
                    selected = Current(true);
                    refreshed = true;
                    if (selected == null || request.session != sessionId) break;
                } else if (!Object.ReferenceEquals(selected, Current())) break;
                var media = Wait(selected.TryGetMediaPropertiesAsync(), 300);
                if (media == null || String.IsNullOrWhiteSpace(media.Title)) continue;
                bool same = SameTrack(request, media);
                if (!Object.ReferenceEquals(selected, Current())) break;
                if (request.op == "PREV" || request.op == "NEXT") {
                    if (!same) return Result("OK");
                    continue;
                }
                if (!same) break;
                if (request.op == "SEEK") {
                    var after = selected.GetTimelineProperties();
                    if (after != null && after.Position.Ticks != initial &&
                        Math.Abs(after.Position.Ticks - target) <= TimeSpan.TicksPerSecond) return Result("OK");
                } else {
                    var status = selected.GetPlaybackInfo().PlaybackStatus;
                    if (request.op == "STOP" && status == Status.Stopped) return Result("OK");
                    if (request.op == "TOGGLE" && status == (playing ? Status.Paused : Status.Playing)) return Result("OK");
                }
            }
        } catch (Exception) {
            return Result("UNCONFIRMED");
        }
        return Result("UNCONFIRMED");
    }

    static object ProcessRequest(Request request, Stopwatch deadline)
    {
        if (request.op == "sample") preferQQ = request.preferQQ;
        try {
            var selected = Current(true);
            if (selected == null || String.IsNullOrWhiteSpace(selected.SourceAppUserModelId)) return Result("NO_PLAYER");
            if (request.op != "sample" && request.session != sessionId) return Result("NO_PLAYER");
            var media = Wait(selected.TryGetMediaPropertiesAsync(), 650);
            if (media == null || String.IsNullOrWhiteSpace(media.Title)) return Result("NO_PLAYER");
            if (request.op == "sample") return Sample(request, selected, media);
            if (!SameTrack(request, media)) return Result("NO_PLAYER");
            return Control(request, selected, deadline);
        } catch (Exception) {
            manager = null;
            Watch(null);
            sessionId = "";
            return Result("FAILED");
        }
    }

    [DllImport("kernel32.dll")]
    static extern IntPtr GetStdHandle(int kind);

    static void Main()
    {
        var encoding = new UTF8Encoding(false);
        using (var pipe = new SafeFileHandle(GetStdHandle(-10), false))
        using (var input = new StreamReader(new FileStream(pipe, FileAccess.Read, 4096, false), encoding, false))
        using (var output = new StreamWriter(Console.OpenStandardOutput(), encoding) { AutoFlush = true }) {
            Task<object> active = null;
            string line;
            while ((line = input.ReadLine()) != null) {
                object response;
                try {
                    var request = line.Length <= 32768 ? Json.Deserialize<Request>(line) : null;
                    if (request == null || String.IsNullOrEmpty(request.op)) response = Result("FAILED");
                    else if (active != null && !active.IsCompleted) response = Result("BUSY");
                    else {
                        var deadline = Stopwatch.StartNew();
                        active = Task.Run(() => ProcessRequest(request, deadline));
                        response = active.Wait(2900) ? active.Result :
                                   Result(request.op == "sample" ? "FAILED" : "UNCONFIRMED");
                    }
                    output.WriteLine(Json.Serialize(response));
                } catch (IOException) {
                    return;
                } catch (Exception) {
                    output.WriteLine("{\"code\":\"FAILED\"}");
                }
            }
        }
    }
}
