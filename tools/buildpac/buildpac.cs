// Builds mu_codemenu.pac from Project+'s mu_menumain.pac using BrawlLib.
//   buildpac <mu_menumain.pac> <help.txt> <mu_codemenu.pac>
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Linq;
using BrawlLib.Internal;
using BrawlLib.SSBB.ResourceNodes;
using BrawlLib.SSBB.Types;
using BrawlLib.Modeling;
using BrawlLib.Wii.Animations;
using BrawlLib.Wii.Textures;

static class BuildPac
{
    const string Row = "MenMainIcon0122_TopN";
    const string Title = "MenMainTitle_TopN";
    const string Background = "MenMainBg_TopN";

    static readonly string Temp = Path.Combine(Path.GetTempPath(), "buildpac" + System.Diagnostics.Process.GetCurrentProcess().Id);

    static IEnumerable<ResourceNode> Walk(ResourceNode n)
    {
        foreach (ResourceNode c in n.Children.ToArray())
        {
            yield return c;
            if (c is ARCNode || c is BRRESNode || c is BRESGroupNode)
                foreach (ResourceNode d in Walk(c)) yield return d;
        }
    }

    static T Copy<T>(ResourceNode from, BRRESNode to) where T : BRESEntryNode
    {
        string file = Path.Combine(Temp, "node");
        from.Export(file);
        T n = to.CreateResource<T>(from.Name);
        n.Replace(file);
        n.Name = from.Name;
        return n;
    }

    // Copies a model with its animations and textures.
    static MDL0Node AddModel(BRRESNode source, BRRESNode to, string name, params string[] extraTextures)
    {
        List<ResourceNode> all = Walk(source).ToList();
        MDL0Node from = (MDL0Node) all.First(n => n is MDL0Node && n.Name == name);
        MDL0Node model = Copy<MDL0Node>(from, to);
        model.Populate();

        HashSet<string> textures = new HashSet<string>(extraTextures), palettes = new HashSet<string>();
        foreach (MDL0MaterialRefNode r in model.FindChildrenByType(null, ResourceType.MDL0MaterialEntry))
        {
            if (!string.IsNullOrEmpty(r.Texture)) textures.Add(r.Texture);
            if (!string.IsNullOrEmpty(r.Palette)) palettes.Add(r.Palette);
        }

        foreach (ResourceNode n in all.Where(n => n.Name == name || n.Name.StartsWith(name + "__")))
        {
            if (n is CHR0Node) Copy<CHR0Node>(n, to);
            else if (n is CLR0Node) Copy<CLR0Node>(n, to);
            else if (n is SRT0Node) Copy<SRT0Node>(n, to);
            else if (n is VIS0Node) Copy<VIS0Node>(n, to);
            else if (n is PAT0Node)
            {
                Copy<PAT0Node>(n, to);
                foreach (PAT0TextureEntryNode e in n.FindChildrenByType(null, ResourceType.PAT0TextureEntry))
                {
                    if (!string.IsNullOrEmpty(e.Texture)) textures.Add(e.Texture);
                    if (!string.IsNullOrEmpty(e.Palette)) palettes.Add(e.Palette);
                }
            }
        }

        foreach (string t in textures.OrderBy(t => t, StringComparer.Ordinal))
        {
            if (Walk(to).Any(n => n is TEX0Node && n.Name == t)) continue;
            ResourceNode tex = all.FirstOrDefault(n => n is TEX0Node && n.Name == t);
            if (tex == null) { Console.WriteLine("warning: " + name + " uses " + t + ", which isn't in the source"); continue; }
            Copy<TEX0Node>(tex, to);
        }
        foreach (string p in palettes.OrderBy(p => p, StringComparer.Ordinal))
        {
            if (Walk(to).Any(n => n is PLT0Node && n.Name == p)) continue;
            ResourceNode pal = all.FirstOrDefault(n => n is PLT0Node && n.Name == p);
            if (pal != null) Copy<PLT0Node>(pal, to);
        }
        return model;
    }

    static MDL0BoneNode AddBone(MDL0Node model, ResourceNode parent, string name, float x, float y, float z)
    {
        MDL0BoneNode b = new MDL0BoneNode { Name = name, _entryIndex = model._linker.BoneCache.Length };
        b.FrameState = b.BindState = FrameState.Neutral;
        parent.AddChild(b, true);
        b.Scale = new Vector3(1, 1, 1);
        b.Translation = new Vector3(x, y, z);
        b.RecalcFrameState();
        b.RecalcBindState(false, false, false);
        model._linker.RegenerateBoneCache();
        return b;
    }

    // MuMsg needs textN, textL, and textR bones for each piece of text.
    static void AddText(MDL0Node model, string parent, int n, float x, float y, float width, float height)
    {
        ResourceNode p = model.FindChildrenByType(null, ResourceType.MDL0Bone).First(b => b.Name == parent);
        MDL0BoneNode t = AddBone(model, p, "textN" + n, x, y, 0.2f);
        AddBone(model, t, "textL" + n, -width / 2, -height / 2, 0);
        AddBone(model, t, "textR" + n, width / 2, height / 2, 0);
    }

    static void Encode(TEX0Node t, TextureConverter format, int width, int height)
    {
        using (Bitmap image = t.GetImage(0))
        using (Bitmap scaled = new Bitmap(width, height, PixelFormat.Format32bppArgb))
        {
            using (Graphics g = Graphics.FromImage(scaled))
            using (ImageAttributes wrap = new ImageAttributes())
            {
                wrap.SetWrapMode(WrapMode.Tile);
                g.CompositingMode = CompositingMode.SourceCopy;
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                g.DrawImage(image, new Rectangle(0, 0, width, height), 0, 0, image.Width, image.Height, GraphicsUnit.Pixel, wrap);
            }
            t.ReplaceRaw(format.EncodeTEX0Texture(scaled, t.LevelOfDetail));
        }
    }

    static ARCEntryNode Entry(ARCEntryNode n, ARCFileType type, short index)
    {
        n.FileType = type;
        n.FileIndex = index;
        return n;
    }

    static int Main(string[] args)
    {
        if (args.Length != 3)
        {
            Console.WriteLine("buildpac <mu_menumain.pac> <help.txt> <mu_codemenu.pac>");
            return 1;
        }
        Directory.CreateDirectory(Temp);
        try
        {
            ResourceNode source = NodeFactory.FromFile(null, args[0]);
            List<BRRESNode> files = Walk(source).OfType<BRRESNode>().ToList();
            Func<string, BRRESNode> holding = name =>
                files.First(f => Walk(f).Any(n => n is MDL0Node && n.Name == name));

            ARCNode pac = new ARCNode { Name = "mu_codemenu" };
            BRRESNode models = new BRRESNode();
            pac.AddChild(models);
            Entry(models, ARCFileType.ModelData, 0);

            string[] icons = Enumerable.Range(1, 13).Select(i => "MenMainRule00mark" + i.ToString("00")).ToArray();
            MDL0Node row = AddModel(holding(Row), models, Row, icons);
            // 0-2 are the label, 3-5 are the value, and 6 is for comments.
            AddText(row, "rotN1", 0, -10.15f, -0.1f, 20.5f, 2.0f);
            AddText(row, "rotN1", 1, -9.85f, 1.05f, 20.5f, 1.5f);
            AddText(row, "rotN1", 2, -10.45f, -0.8f, 20.5f, 1.5f);
            AddText(row, "rotN1", 3, 12.6f, -0.1f, 14.4f, 2.0f);
            AddText(row, "rotN1", 4, 12.9f, 1.05f, 14.4f, 1.5f);
            AddText(row, "rotN1", 5, 12.3f, -0.8f, 14.4f, 1.5f);
            AddText(row, "rotN1", 6, 0, -0.1f, 40.8f, 2.0f);

            MDL0Node title = AddModel(holding(Title), models, Title);
            AddText(title, "frameup", 1, -11.5f, -1.5f, 21.0f, 2.2f);
            AddText(title, "frameup", 2, 21.0f, -1.7f, 8.0f, 1.4f);
            AddText(title, "frameunder", 3, 0, -4.5f, 46.0f, 1.4f);
            MDL0BoneNode line = (MDL0BoneNode) title.FindChildrenByType(null, ResourceType.MDL0Bone).First(b => b.Name == "textN0");
            Vector3 at = line.Translation;
            AddText(title, line.Parent.Name, 4, at._x, at._y + 1.0f, 46.0f, 1.4f);
            AddText(title, line.Parent.Name, 5, at._x, at._y - 0.7f, 46.0f, 1.4f);
            VIS0Node vis = Walk(models).OfType<VIS0Node>().First(v => v.Name == Title);
            // Hides the title textures, since the plugin prints the title. circle1 and circle2 are the sweep
            // over the help text, and it gets stuck on screen when the animation stops.
            foreach (string s in new[] {"japanese", "japanese1", "japanese_1", "pPlane63", "pPlane63_1", "circle1", "circle2"})
            {
                VIS0EntryNode e = (VIS0EntryNode) vis.FindChild(s, false);
                e.MakeConstant(false);
            }

            string first = "MenMainTtlJ.00";
            foreach (PAT0TextureEntryNode e in Walk(models).OfType<PAT0Node>().SelectMany(p => p.FindChildrenByType(null, ResourceType.PAT0TextureEntry)))
                if (e.Texture.StartsWith("MenMainTtlJ.")) e.Texture = first;
            foreach (TEX0Node t in Walk(models).OfType<TEX0Node>())
                if (t.Name.StartsWith("MenMainTtlJ.") && t.Name != first) t.Remove();

            AddModel(holding(Background), models, Background);
            // Shrinks the background textures to fit in the Sound heap.
            foreach (TEX0Node t in Walk(models).OfType<TEX0Node>().Where(t => t.Name.StartsWith("tk_")))
            {
                TextureConverter format = t.Format == WiiPixelFormat.IA8 ? TextureConverter.IA4
                    : t.Format == WiiPixelFormat.I8 ? TextureConverter.I4
                    : TextureConverter.Get(t.Format);
                if (t.Name == "tk_last_universe01") Encode(t, format, t.Width / 2, t.Height);
                else if (t.Name == "tk_nagare_indirect01") Encode(t, format, t.Width / 2, t.Height / 2);
                else if (format != TextureConverter.Get(t.Format)) Encode(t, format, t.Width, t.Height);
            }
            foreach (MDL0Node m in Walk(models).OfType<MDL0Node>()) m.Rebuild(true);

            short index = 0;
            foreach (string scene in new[] {"DefaultScene", "DefaultSceneWide"})
            {
                BRRESNode camera = new BRRESNode();
                pac.AddChild(camera);
                Entry(camera, ARCFileType.SceneData, index++);
                Copy<SCN0Node>(Walk(source).First(n => n is SCN0Node && n.Name == scene), camera);
            }

            MSBinNode help = new MSBinNode { Name = "Help" };
            help._strings = File.ReadAllLines(args[1]).Where(l => l.Length > 0).ToList();
            pac.AddChild(help);
            Entry(help, ARCFileType.MiscData, 0);

            pac.Export(args[2]);
            Console.WriteLine(args[2] + ": " + new FileInfo(args[2]).Length + " bytes");
        }
        finally
        {
            Directory.Delete(Temp, true);
        }
        return 0;
    }
}
