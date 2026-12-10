// Pica-Pau Recomp launcher / first-run setup.
//
// Ships next to kit/ in the release. It never contains game code: on first
// run it asks for the player's own ROM, checks it, generates the game's C
// code from it with the bundled recompiler, compiles and links it with the
// bundled GCC, and installs the result in the data folder. Later runs start
// the built game directly. A new release (different kit) rebuilds once and
// keeps settings, saves, mods and graphics packs.
//
// GUI:      PicaPauRecomp.exe [--data <dir>] [--setup]
// Console:  PicaPauRecomp.exe --prepare --rom <file> [--data <dir>]   (--game=<file> also accepted)
//           (prints "progress <0..1> <text>" lines; for RecompLauncher)
//
// Build (C# 5, .NET Framework 4.x csc, no other dependency):
//   csc /target:winexe /out:PicaPauRecomp.exe /r:System.Web.Extensions.dll PicaPauLauncher.cs
using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;

static class L
{
    // Brazilian Portuguese when Windows' display language is Portuguese,
    // English otherwise (the game, its launcher and its menus follow the same
    // rule). PICAPAU_LANG=en|pt overrides it.
    public static bool Pt = Detect();
    static bool Detect()
    {
        string e = Environment.GetEnvironmentVariable("PICAPAU_LANG");
        if (!string.IsNullOrEmpty(e)) return e.StartsWith("p", StringComparison.OrdinalIgnoreCase);
        return CultureInfo.CurrentUICulture.TwoLetterISOLanguageName == "pt";
    }
    public static string T(string en, string pt) { return Pt ? pt : en; }
}

class RomCheck
{
    public long Size; public string Crc32, Sha256, Serial;

    public static RomCheck FromKit(Dictionary<string, object> cart)
    {
        var r = new RomCheck();
        r.Size = Convert.ToInt64(cart["size"]);
        r.Crc32 = ((string)cart["crc32"]).ToUpperInvariant();
        r.Sha256 = ((string)cart["sha256"]).ToLowerInvariant();
        r.Serial = cart.ContainsKey("serial") ? (string)cart["serial"] : "";
        return r;
    }

    static uint[] table;
    public static string Crc(byte[] b)
    {
        if (table == null)
        {
            table = new uint[256];
            for (uint i = 0; i < 256; i++)
            {
                uint c = i;
                for (int k = 0; k < 8; k++) c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                table[i] = c;
            }
        }
        uint crc = 0xFFFFFFFFu;
        foreach (byte x in b) crc = table[(crc ^ x) & 0xFF] ^ (crc >> 8);
        return (crc ^ 0xFFFFFFFFu).ToString("X8");
    }

    public static string Sha(byte[] b)
    {
        using (var s = SHA256.Create())
            return BitConverter.ToString(s.ComputeHash(b)).Replace("-", "").ToLowerInvariant();
    }

    // Returns null when the file is the expected cartridge, else a reason.
    public string Verify(string path, out string sha)
    {
        sha = null;
        if (!File.Exists(path)) return L.T("File not found.", "Arquivo não encontrado.");
        long len = new FileInfo(path).Length;
        if (len != Size)
            return string.Format(L.T("Wrong size: {0:N0} bytes (expected {1:N0}). Use an unmodified, unheadered dump.",
                                        "Tamanho errado: {0:N0} bytes (esperado {1:N0}). Use um dump sem modificações e sem cabeçalho."), len, Size);
        byte[] b = File.ReadAllBytes(path);
        string serial = Encoding.ASCII.GetString(b, 0x180, 14);
        if (Serial.Length > 0 && serial != Serial)
        {
            if (serial.StartsWith(Serial.Substring(0, Math.Min(10, Serial.Length))))
                return string.Format(L.T("Wrong revision: {0} (expected {1}).", "Revisão errada: {0} (esperada {1})."), serial.Trim(), Serial);
            return L.T("This is not Férias Frustradas do Pica-Pau (Mega Drive, Brazil).",
                          "Este arquivo não é Férias Frustradas do Pica-Pau (Mega Drive, Brasil).");
        }
        string crc = Crc(b);
        if (crc != Crc32)
            return string.Format(L.T("Checksum mismatch (CRC32 {0}, expected {1}). The dump is modified or damaged.",
                                        "Checksum diferente (CRC32 {0}, esperado {1}). O dump está modificado ou danificado."), crc, Crc32);
        sha = Sha(b);
        if (sha != Sha256)
            return L.T("SHA-256 mismatch. The dump is modified or damaged.", "SHA-256 diferente. O dump está modificado ou danificado.");
        return null;
    }
}

class Builder
{
    public string AppDir, KitDir, DataDir, GameDir, WorkDir;
    public Dictionary<string, object> Kit;
    public string KitHash;
    public Action<double, string> Progress = delegate { };
    public Action<string> Log = delegate { };
    public volatile bool Cancel;

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
    static extern int GetShortPathName(string longPath, StringBuilder shortPath, int bufSize);

    public Builder(string dataOverride)
    {
        AppDir = Path.GetDirectoryName(Application.ExecutablePath);
        KitDir = Path.Combine(AppDir, "kit");
        string kitJson = Path.Combine(KitDir, "kit.json");
        if (!File.Exists(kitJson))
            throw new Exception(L.T("The kit folder is missing. Extract the whole release zip and try again.",
                                       "A pasta kit não foi encontrada. Extraia o zip completo da versão e tente de novo."));
        byte[] kj = File.ReadAllBytes(kitJson);
        KitHash = RomCheck.Sha(kj);
        Kit = new JavaScriptSerializer().Deserialize<Dictionary<string, object>>(Encoding.UTF8.GetString(kj));
        if (!string.IsNullOrEmpty(dataOverride)) DataDir = Path.GetFullPath(dataOverride);
        else if (File.Exists(Path.Combine(AppDir, "portable.txt"))) DataDir = Path.Combine(AppDir, "data");
        else DataDir = Path.Combine(Environment.GetEnvironmentVariable("LOCALAPPDATA") ?? Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "PicaPauRecomp");
        GameDir = Path.Combine(DataDir, "game");
        WorkDir = Path.Combine(DataDir, "work");
    }

    public RomCheck Cartridge { get { return RomCheck.FromKit((Dictionary<string, object>)Kit["cartridge"]); } }
    public string Target { get { return (string)Kit["target"]; } }
    public string GameExe { get { return Path.Combine(GameDir, Target + ".exe"); } }
    string StampPath { get { return Path.Combine(GameDir, "build.stamp"); } }
    string RomCfg { get { return Path.Combine(GameDir, "rom-PICAPAU.cfg"); } }

    public string RememberedRom()
    {
        try { return File.Exists(RomCfg) ? File.ReadAllText(RomCfg).Trim() : null; } catch { return null; }
    }

    // Built for this kit and this ROM?
    public bool IsCurrent(string romSha)
    {
        if (!File.Exists(GameExe) || !File.Exists(StampPath)) return false;
        string s = File.ReadAllText(StampPath);
        return s.Contains("kit=" + KitHash) && (romSha == null || s.Contains("rom=" + romSha));
    }

    // Tools are MinGW programs (ANSI argv): hand them 8.3 names for folders
    // whose names are not plain ASCII.
    static string Safe(string p)
    {
        p = Path.GetFullPath(p);
        if (p.All(c => c < 128)) return p.Replace('\\', '/');
        var sb = new StringBuilder(1024);
        string probe = p;
        string tail = "";
        while (!Directory.Exists(probe) && !File.Exists(probe))
        {
            tail = "/" + Path.GetFileName(probe) + tail;
            probe = Path.GetDirectoryName(probe);
        }
        if (GetShortPathName(probe, sb, sb.Capacity) > 0) return (sb.ToString() + tail).Replace('\\', '/');
        return p.Replace('\\', '/');
    }

    string Sub(string s, Dictionary<string, string> vars)
    {
        foreach (var kv in vars) s = s.Replace(kv.Key, kv.Value);
        return s;
    }

    static string Quote(string a)
    {
        if (a.Length > 0 && a.IndexOfAny(new[] { ' ', '\t', '"' }) < 0) return a;
        var sb = new StringBuilder("\"");
        int bs = 0;
        foreach (char c in a)
        {
            if (c == '\\') { bs++; continue; }
            if (c == '"') { sb.Append('\\', bs * 2 + 1); sb.Append('"'); bs = 0; continue; }
            sb.Append('\\', bs); bs = 0; sb.Append(c);
        }
        sb.Append('\\', bs * 2);
        sb.Append('"');
        return sb.ToString();
    }

    int Run(string exe, IEnumerable<string> args, string cwd, StringBuilder output)
    {
        var psi = new ProcessStartInfo(exe, string.Join(" ", args.Select(Quote)));
        psi.WorkingDirectory = cwd;
        psi.UseShellExecute = false;
        psi.CreateNoWindow = true;
        psi.RedirectStandardOutput = true;
        psi.RedirectStandardError = true;
        string tc = Path.Combine(KitDir, "mingw64", "bin");
        psi.EnvironmentVariables["PATH"] = tc + ";" + Environment.GetFolderPath(Environment.SpecialFolder.System);
        foreach (var v in new[] { "C_INCLUDE_PATH", "CPATH", "LIBRARY_PATH", "GCC_EXEC_PREFIX", "COMPILER_PATH" })
            psi.EnvironmentVariables.Remove(v);
        string tmp = Path.Combine(WorkDir, "tmp");
        Directory.CreateDirectory(tmp);
        psi.EnvironmentVariables["TMP"] = Safe(tmp);
        psi.EnvironmentVariables["TEMP"] = Safe(tmp);
        using (var p = Process.Start(psi))
        {
            var o = p.StandardOutput.ReadToEndAsync();
            var e = p.StandardError.ReadToEndAsync();
            p.WaitForExit();
            if (output != null) { output.Append(o.Result); output.Append(e.Result); }
            return p.ExitCode;
        }
    }

    List<string> Strings(object o) { return ((ArrayList)o).Cast<object>().Select(x => (string)x).ToList(); }
    Dictionary<string, object> D(string k) { return (Dictionary<string, object>)Kit[k]; }

    public void Build(string rom, string romSha)
    {
        Directory.CreateDirectory(DataDir);
        if (Directory.Exists(WorkDir)) Directory.Delete(WorkDir, true);
        string stage = Path.Combine(WorkDir, "generated");
        string objDir = Path.Combine(WorkDir, "obj");
        Directory.CreateDirectory(stage);
        Directory.CreateDirectory(objDir);
        var vars = new Dictionary<string, string>();
        vars["{KIT}"] = Safe(KitDir);
        vars["{ROM}"] = Safe(rom);
        vars["{STAGE}"] = Safe(stage);

        // 1. Generate C code from the ROM.
        Progress(0.02, L.T("Recompiling the game code from your ROM...", "Recompilando o código do jogo a partir da sua ROM..."));
        var gen = D("generate");
        var outp = new StringBuilder();
        int rc = Run(Sub((string)gen["program"], vars), Strings(gen["args"]).Select(a => Sub(a, vars)),
                     Sub((string)gen["cwd"], vars), outp);
        File.WriteAllText(Path.Combine(WorkDir, "generate.log"), outp.ToString());
        if (rc != 0) throw new Exception(L.T("The recompiler failed. See ", "O recompilador falhou. Veja ") + Path.Combine(WorkDir, "generate.log"));
        if (Cancel) throw new OperationCanceledException();

        // 2. Compile the generated sources in parallel.
        var comp = D("compile");
        var cargs = Strings(comp["args"]);
        var sources = ((ArrayList)comp["sources"]).Cast<Dictionary<string, object>>().ToList();
        string gcc = Sub((string)comp["program"], vars);
        int done = 0;
        var errors = new List<string>();
        var objFor = new Dictionary<string, string>();
        foreach (var s in sources) objFor[(string)s["object"]] = Path.Combine(objDir, (string)s["source"] + ".o");
        Progress(0.12, L.T("Compiling...", "Compilando..."));
        var opts = new ParallelOptions();
        opts.MaxDegreeOfParallelism = Math.Max(1, Environment.ProcessorCount);
        Parallel.ForEach(sources, opts, (s, st) =>
        {
            if (Cancel || errors.Count > 0) { st.Stop(); return; }
            string src = Path.Combine(stage, (string)s["source"]);
            var v = new Dictionary<string, string>(vars);
            v["{SRC}"] = Safe(src);
            v["{OBJ}"] = Safe(objFor[(string)s["object"]]);
            var o = new StringBuilder();
            int r = Run(gcc, cargs.Select(a => Sub(a, v)), Safe(stage), o);
            lock (errors)
            {
                if (r != 0) errors.Add((string)s["source"] + ":\r\n" + o);
                done++;
                Progress(0.12 + 0.78 * done / sources.Count,
                         string.Format(L.T("Compiling ({0}/{1})...", "Compilando ({0}/{1})..."), done, sources.Count));
            }
        });
        if (Cancel) throw new OperationCanceledException();
        if (errors.Count > 0)
        {
            File.WriteAllText(Path.Combine(WorkDir, "compile.log"), string.Join("\r\n", errors));
            throw new Exception(L.T("Compiling failed. See ", "A compilação falhou. Veja ") + Path.Combine(WorkDir, "compile.log"));
        }

        // 3. Link with the prebuilt engine.
        Progress(0.91, L.T("Linking...", "Ligando (link)..."));
        var link = D("link");
        string kitBuild = Path.Combine(KitDir, "build");
        string outExe = Path.Combine(WorkDir, Target + ".exe");
        var rsp = new StringBuilder();
        foreach (Dictionary<string, object> o in (ArrayList)link["objects"])
        {
            string p = (string)o["path"];
            string full = (bool)o["generated"] ? objFor[p] : Path.Combine(kitBuild, p);
            rsp.Append(Quote(Safe(full).Replace('\\', '/'))).Append('\n');
        }
        foreach (string l in Strings(link["libraries"])) rsp.Append(Quote(Sub(l, vars))).Append('\n');
        string rspPath = Path.Combine(WorkDir, "link.rsp");
        File.WriteAllText(rspPath, rsp.ToString());
        var largs = Strings(link["args"]).Select(a => Sub(a, vars)).ToList();
        largs.Add("@" + Safe(rspPath));
        largs.Add("-o"); largs.Add(Safe(outExe));
        outp.Clear();
        rc = Run(Sub((string)link["program"], vars), largs, Safe(kitBuild), outp);
        File.WriteAllText(Path.Combine(WorkDir, "link.log"), outp.ToString());
        if (rc != 0 || !File.Exists(outExe))
            throw new Exception(L.T("Linking failed. See ", "O link falhou. Veja ") + Path.Combine(WorkDir, "link.log"));

        // 4. Install: only program files are replaced; settings, saves, mods,
        //    graphics packs and logs in the game folder are left alone.
        Progress(0.96, L.T("Installing...", "Instalando..."));
        Directory.CreateDirectory(GameDir);
        Directory.CreateDirectory(Path.Combine(GameDir, "graphics_packs"));
        CopyTree(Path.Combine(KitDir, "runtime"), GameDir);
        File.Copy(outExe, GameExe, true);
        File.WriteAllText(RomCfg, rom + "\n");
        File.WriteAllText(StampPath, "kit=" + KitHash + "\nrom=" + romSha + "\nversion=" + Kit["version"] + "\n");
        try { Directory.Delete(WorkDir, true); } catch { }
        Progress(1.0, L.T("Done.", "Pronto."));
    }

    static void CopyTree(string from, string to)
    {
        foreach (string d in Directory.GetDirectories(from, "*", SearchOption.AllDirectories))
            Directory.CreateDirectory(Path.Combine(to, d.Substring(from.Length + 1)));
        foreach (string f in Directory.GetFiles(from, "*", SearchOption.AllDirectories))
            File.Copy(f, Path.Combine(to, f.Substring(from.Length + 1)), true);
    }

    public void SetRom(string rom)
    {
        Directory.CreateDirectory(GameDir);
        File.WriteAllText(RomCfg, rom + "\n");
    }

    // Starts the built game and waits for it, so a front end that started
    // this launcher (RecompLauncher) sees the game's lifetime and exit code.
    public int Launch(bool wait)
    {
        var psi = new ProcessStartInfo(GameExe);
        psi.WorkingDirectory = GameDir;
        psi.UseShellExecute = false;
        var p = Process.Start(psi);
        if (!wait) return 0;
        p.WaitForExit();
        return p.ExitCode;
    }
}

class SetupForm : Form
{
    Builder b;
    Label info, status;
    ProgressBar bar;
    Button pick, cancel;
    Thread worker;
    float k = 1f;
    int S(int v) { return (int)Math.Round(v * k); }

    public SetupForm(Builder builder, string message)
    {
        b = builder;
        Text = "Pica-Pau Recomp";
        FormBorderStyle = FormBorderStyle.FixedDialog;
        MaximizeBox = false;
        StartPosition = FormStartPosition.CenterScreen;
        using (var g = CreateGraphics()) k = g.DpiX / 96f;
        ClientSize = new Size(S(520), S(230));
        Font = new Font("Segoe UI", 9.5f);
        try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }

        var title = new Label();
        title.Text = L.T("Férias Frustradas do Pica-Pau — native PC version", "Férias Frustradas do Pica-Pau — versão nativa para PC");
        title.Font = new Font("Segoe UI", 12f, FontStyle.Bold);
        title.SetBounds(S(16), S(12), S(490), S(28));
        Controls.Add(title);

        info = new Label();
        info.Text = message ?? L.T(
            "Select your own copy of the original Mega Drive cartridge (Brazil, 1 MB .md/.bin/.gen). " +
            "It is checked and then turned into the PC game on this computer; this happens only once.",
            "Selecione a sua cópia do cartucho original de Mega Drive (Brasil, 1 MB .md/.bin/.gen). " +
            "Ela é verificada e transformada no jogo para PC neste computador; isso só acontece uma vez.");
        info.SetBounds(S(16), S(46), S(490), S(64));
        Controls.Add(info);

        bar = new ProgressBar();
        bar.SetBounds(S(16), S(118), S(488), S(22));
        bar.Maximum = 1000;
        Controls.Add(bar);

        status = new Label();
        status.SetBounds(S(16), S(146), S(488), S(22));
        Controls.Add(status);

        pick = new Button();
        pick.Text = L.T("Select ROM...", "Selecionar ROM...");
        pick.SetBounds(S(16), S(184), S(160), S(32));
        pick.Click += delegate { PickRom(); };
        Controls.Add(pick);

        cancel = new Button();
        cancel.Text = L.T("Close", "Fechar");
        cancel.SetBounds(S(404), S(184), S(100), S(32));
        cancel.Click += delegate { b.Cancel = true; Close(); };
        Controls.Add(cancel);

        var folder = new LinkLabel();
        folder.Text = L.T("Open data folder", "Abrir pasta de dados");
        folder.SetBounds(S(190), S(192), S(200), S(22));
        folder.LinkClicked += delegate
        {
            Directory.CreateDirectory(b.DataDir);
            Process.Start("explorer.exe", "\"" + b.DataDir + "\"");
        };
        Controls.Add(folder);
        FormClosing += (s, e) => { b.Cancel = true; };
    }

    void PickRom()
    {
        using (var d = new OpenFileDialog())
        {
            d.Title = L.T("Select the Woody Woodpecker ROM", "Selecione a ROM do Pica-Pau");
            d.Filter = L.T("Mega Drive ROM", "ROM de Mega Drive") + " (*.md;*.bin;*.gen)|*.md;*.bin;*.gen|" + L.T("All files", "Todos os arquivos") + " (*.*)|*.*";
            if (d.ShowDialog(this) != DialogResult.OK) return;
            UseRom(d.FileName);
        }
    }

    public void UseRom(string file)
    {
        {
            string sha;
            string why = b.Cartridge.Verify(file, out sha);
            if (why != null)
            {
                MessageBox.Show(this, why, L.T("This ROM can't be used", "Esta ROM não pode ser usada"),
                                MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }
            if (b.IsCurrent(sha))
            {
                b.SetRom(file);
                b.Launch(false);
                Close();
                return;
            }
            StartBuild(file, sha);
        }
    }

    void StartBuild(string rom, string sha)
    {
        pick.Enabled = false;
        cancel.Text = L.T("Cancel", "Cancelar");
        info.Text = L.T("ROM verified. Building the game on this computer; this usually takes about a minute...",
                           "ROM verificada. Montando o jogo neste computador; isso costuma levar cerca de um minuto...");
        b.Progress = (p, t) => BeginInvoke((Action)(() =>
        {
            bar.Value = Math.Max(0, Math.Min(1000, (int)(p * 1000)));
            status.Text = t;
        }));
        worker = new Thread(() =>
        {
            try
            {
                b.Build(rom, sha);
                BeginInvoke((Action)(() => { b.Launch(false); Close(); }));
            }
            catch (OperationCanceledException) { }
            catch (Exception ex)
            {
                BeginInvoke((Action)(() =>
                {
                    MessageBox.Show(this, ex.Message, "Pica-Pau Recomp", MessageBoxButtons.OK, MessageBoxIcon.Error);
                    pick.Enabled = true;
                    cancel.Text = L.T("Close", "Fechar");
                }));
            }
        });
        worker.IsBackground = true;
        worker.Start();
    }
}

static class Program
{
    [DllImport("kernel32.dll")] static extern bool AttachConsole(int pid);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();

    // "--name value" or "--name=value"
    static string Arg(string[] a, string name)
    {
        int i = Array.IndexOf(a, name);
        if (i >= 0 && i + 1 < a.Length) return a[i + 1];
        foreach (string x in a)
            if (x.StartsWith(name + "=")) return x.Substring(name.Length + 1);
        return null;
    }

    [STAThread]
    static int Main(string[] args)
    {
        string data = Arg(args, "--data");
        if (args.Contains("--prepare")) return Prepare(Arg(args, "--rom") ?? Arg(args, "--game"), data);

        try { SetProcessDPIAware(); } catch { }
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        Builder b;
        try { b = new Builder(data); }
        catch (Exception ex)
        {
            MessageBox.Show(ex.Message, "Pica-Pau Recomp", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        }
        string message = null;
        if (!args.Contains("--setup") && b.IsCurrent(null))
        {
            string rom = b.RememberedRom();
            string sha;
            if (rom != null && b.Cartridge.Verify(rom, out sha) == null && b.IsCurrent(sha))
            {
                return b.Launch(true);
            }
            message = L.T("The ROM used before was moved or changed. Select it again (the game is not rebuilt if it is the same ROM).",
                             "A ROM usada antes foi movida ou alterada. Selecione-a de novo (o jogo não é recompilado se for a mesma ROM).");
        }
        else if (File.Exists(b.GameExe))
            message = L.T("A new version was installed. Select your ROM once more to update the game; your settings and saves are kept.",
                             "Uma nova versão foi instalada. Selecione sua ROM mais uma vez para atualizar o jogo; suas configurações e saves são mantidos.");
        var form = new SetupForm(b, message);
        string given = Arg(args, "--rom") ?? Arg(args, "--game");
        if (given == null && args.Length == 1 && File.Exists(args[0])) given = args[0];   // ROM dropped on the exe
        if (given != null) form.Shown += delegate { form.UseRom(Path.GetFullPath(given)); };
        Application.Run(form);
        return 0;
    }

    // RecompLauncher "prepare" step: progress lines on stdout.
    static int Prepare(string rom, string data)
    {
        AttachConsole(-1);
        var stdout = new StreamWriter(Console.OpenStandardOutput());
        stdout.AutoFlush = true;
        try
        {
            var b = new Builder(data);
            if (rom == null) { stdout.WriteLine("wrong-input game no ROM given"); return 2; }
            string sha;
            string why = b.Cartridge.Verify(rom, out sha);
            if (why != null) { stdout.WriteLine("wrong-input game " + why); return 2; }
            if (b.IsCurrent(sha)) { b.SetRom(rom); stdout.WriteLine("progress 1 Already built"); return 0; }
            b.Progress = (p, t) => stdout.WriteLine("progress " + p.ToString("0.000", CultureInfo.InvariantCulture) + " " + t);
            b.Build(rom, sha);
            return 0;
        }
        catch (Exception ex)
        {
            stdout.WriteLine("error " + ex.Message);
            return 1;
        }
    }
}
