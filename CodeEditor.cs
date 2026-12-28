using System;
using System.Drawing;
using System.IO;
using System.Text;
using System.Windows.Forms;

namespace CodeEditor
{
    public class MainForm : Form
    {
        RichTextBox editor;
        Panel lineNumPanel;
        StatusStrip statusBar;
        ToolStripStatusLabel statusLabel;
        MenuStrip mainMenu;
        Timer highlightTimer;
        string filePath = "";
        bool modified = false;
        bool highlighting = false;

        static readonly Color COL_KW = Color.FromArgb(0, 0, 200);
        static readonly Color COL_STR = Color.FromArgb(180, 0, 0);
        static readonly Color COL_CMT = Color.FromArgb(0, 128, 0);
        static readonly Color COL_PRE = Color.FromArgb(128, 0, 128);
        static readonly Color COL_NUM = Color.FromArgb(0, 128, 128);
        static readonly Color LINENUM_BG = Color.FromArgb(240, 240, 240);
        static readonly Color LINENUM_FG = Color.FromArgb(140, 140, 140);
        static readonly Color LINENUM_BR = Color.FromArgb(210, 210, 210);

        static readonly string KW = "auto,break,case,catch,char,class,const,continue,default,"
            + "delete,do,double,else,enum,extern,false,float,for,friend,goto,if,inline,int,long,"
            + "mutable,namespace,new,noexcept,nullptr,operator,override,private,protected,public,"
            + "register,return,short,signed,sizeof,static,struct,switch,template,this,throw,true,"
            + "try,typedef,typeid,typename,union,unsigned,using,virtual,void,volatile,while,"
            + "include,define,undef,ifdef,ifndef,endif,pragma,once";

        public MainForm()
        {
            Text = "Starlight CodeClient";
            Size = new Size(960, 680);
            StartPosition = FormStartPosition.CenterScreen;
            Font = new Font("Segoe UI", 9f);

            mainMenu = new MenuStrip();

            var fileMenu = new ToolStripMenuItem("文件(&F)");
            var mNew = new ToolStripMenuItem("新建(&N)"); mNew.ShortcutKeys = Keys.Control | Keys.N; mNew.Click += delegate { NewFile(); };
            var mOpen = new ToolStripMenuItem("打开(&O)..."); mOpen.ShortcutKeys = Keys.Control | Keys.O; mOpen.Click += delegate { OpenFile(); };
            var mSave = new ToolStripMenuItem("保存(&S)"); mSave.ShortcutKeys = Keys.Control | Keys.S; mSave.Click += delegate { SaveFile(); };
            var mSaveAs = new ToolStripMenuItem("另存为(&A)..."); mSaveAs.Click += delegate { SaveFileAs(); };
            var mExit = new ToolStripMenuItem("退出(&X)"); mExit.Click += delegate { Close(); };
            fileMenu.DropDownItems.AddRange(new ToolStripItem[] {
                mNew, mOpen, new ToolStripSeparator(), mSave, mSaveAs, new ToolStripSeparator(), mExit
            });

            var editMenu = new ToolStripMenuItem("编辑(&E)");
            var mUndo = new ToolStripMenuItem("撤销(&U)"); mUndo.ShortcutKeys = Keys.Control | Keys.Z; mUndo.Click += delegate { editor.Undo(); };
            var mRedo = new ToolStripMenuItem("重做(&R)"); mRedo.ShortcutKeys = Keys.Control | Keys.Y; mRedo.Click += delegate { editor.Redo(); };
            var mCut = new ToolStripMenuItem("剪切(&T)"); mCut.ShortcutKeys = Keys.Control | Keys.X; mCut.Click += delegate { editor.Cut(); };
            var mCopy = new ToolStripMenuItem("复制(&C)"); mCopy.ShortcutKeys = Keys.Control | Keys.C; mCopy.Click += delegate { editor.Copy(); };
            var mPaste = new ToolStripMenuItem("粘贴(&P)"); mPaste.ShortcutKeys = Keys.Control | Keys.V; mPaste.Click += delegate { editor.Paste(); };
            var mSelAll = new ToolStripMenuItem("全选(&L)"); mSelAll.ShortcutKeys = Keys.Control | Keys.A; mSelAll.Click += delegate { editor.SelectAll(); };
            var mFind = new ToolStripMenuItem("查找(&F)..."); mFind.ShortcutKeys = Keys.Control | Keys.F; mFind.Click += delegate { DoFind(); };
            var mGoto = new ToolStripMenuItem("转到行(&G)..."); mGoto.ShortcutKeys = Keys.Control | Keys.G; mGoto.Click += delegate { DoGoToLine(); };
            editMenu.DropDownItems.AddRange(new ToolStripItem[] {
                mUndo, mRedo, new ToolStripSeparator(), mCut, mCopy, mPaste,
                new ToolStripSeparator(), mSelAll, new ToolStripSeparator(), mFind, mGoto
            });

            var viewMenu = new ToolStripMenuItem("视图(&V)");
            var mWrap = new ToolStripMenuItem("自动换行(&W)"); mWrap.CheckOnClick = true;
            mWrap.Click += delegate { editor.WordWrap = mWrap.Checked; UpdateStatus(); };
            var mZoomIn = new ToolStripMenuItem("放大(&I)"); mZoomIn.ShortcutKeys = Keys.Control | Keys.Oemplus; mZoomIn.Click += delegate { Zoom(1); };
            var mZoomOut = new ToolStripMenuItem("缩小(&O)"); mZoomOut.ShortcutKeys = Keys.Control | Keys.OemMinus; mZoomOut.Click += delegate { Zoom(-1); };
            viewMenu.DropDownItems.AddRange(new ToolStripItem[] { mWrap, new ToolStripSeparator(), mZoomIn, mZoomOut });

            var helpMenu = new ToolStripMenuItem("帮助(&H)");
            var mAbout = new ToolStripMenuItem("关于(&A)"); mAbout.Click += delegate { DoAbout(); };
            helpMenu.DropDownItems.Add(mAbout);

            mainMenu.Items.AddRange(new ToolStripItem[] { fileMenu, editMenu, viewMenu, helpMenu });
            Controls.Add(mainMenu);

            lineNumPanel = new Panel();
            lineNumPanel.BackColor = LINENUM_BG;
            lineNumPanel.Paint += LineNum_Paint;
            Controls.Add(lineNumPanel);

            editor = new RichTextBox();
            editor.Font = new Font("Consolas", 11f);
            editor.WordWrap = false;
            editor.AcceptsTab = true;
            editor.DetectUrls = false;
            editor.BackColor = Color.White;
            editor.BorderStyle = BorderStyle.None;
            editor.ScrollBars = RichTextBoxScrollBars.Both;
            editor.SelectionTabs = new int[] { 40, 80, 120, 160, 200 };
            editor.TextChanged += delegate { if (!highlighting) { modified = true; UpdateTitle(); StartHL(); } };
            editor.SelectionChanged += delegate { UpdateStatus(); lineNumPanel.Invalidate(); };
            editor.VScroll += delegate { lineNumPanel.Invalidate(); };
            editor.KeyDown += EditorKeyDown;
            Controls.Add(editor);

            statusBar = new StatusStrip();
            statusLabel = new ToolStripStatusLabel();
            statusLabel.TextAlign = ContentAlignment.MiddleLeft;
            statusBar.Items.Add(statusLabel);
            Controls.Add(statusBar);

            highlightTimer = new Timer();
            highlightTimer.Interval = 400;
            highlightTimer.Tick += delegate { highlightTimer.Stop(); DoHighlight(); };

            KeyPreview = true;
            Resize += delegate { DoLayout(); };
            Shown += delegate { DoLayout(); editor.Focus(); };
        }

        void DoLayout()
        {
            int top = mainMenu.Height;
            int sbH = statusBar.Height;
            int h = ClientSize.Height - top - sbH;
            lineNumPanel.SetBounds(0, top, 55, h);
            editor.SetBounds(56, top, ClientSize.Width - 56, h);
        }

        int GetFirstVisibleLine()
        {
            int pos = editor.GetCharIndexFromPosition(new Point(1, 1));
            return editor.GetLineFromCharIndex(pos);
        }

        // ── Line Numbers ──
        void LineNum_Paint(object sender, PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.Clear(LINENUM_BG);
            using (Pen pen = new Pen(LINENUM_BR))
                g.DrawLine(pen, lineNumPanel.Width - 1, 0, lineNumPanel.Width - 1, lineNumPanel.Height);

            using (Font font = new Font("Consolas", editor.Font.Size))
            using (SolidBrush brush = new SolidBrush(LINENUM_FG))
            using (StringFormat sf = new StringFormat())
            {
                sf.Alignment = StringAlignment.Far;
                sf.LineAlignment = StringAlignment.Center;

                int first = GetFirstVisibleLine();
                int lh = TextRenderer.MeasureText("W", font).Height;
                int vis = lineNumPanel.Height / lh + 2;
                int total = editor.GetLineFromCharIndex(editor.TextLength) + 1;

                for (int i = first; i < first + vis && i <= total; i++)
                {
                    int ci = editor.GetFirstCharIndexFromLine(i);
                    if (ci < 0) continue;
                    Point pt = editor.GetPositionFromCharIndex(ci);
                    Rectangle rc = new Rectangle(4, pt.Y, lineNumPanel.Width - 8, lh);
                    g.DrawString(i.ToString(), font, brush, rc, sf);
                }
            }
        }

        // ── Syntax Highlighting ──
        void StartHL()
        {
            highlightTimer.Stop();
            highlightTimer.Start();
        }

        void DoHighlight()
        {
            if (editor.TextLength == 0) return;
            highlighting = true;

            int selS = editor.SelectionStart;
            int selL = editor.SelectionLength;

            int firstLine = GetFirstVisibleLine();
            int sLine = Math.Max(0, firstLine - 2);
            int eLine = Math.Min(editor.GetLineFromCharIndex(editor.TextLength) + 1, firstLine + 50);
            int sChar = editor.GetFirstCharIndexFromLine(sLine);
            int eChar = editor.GetFirstCharIndexFromLine(eLine);
            if (eChar < 0) eChar = editor.TextLength;

            editor.Select(sChar, eChar - sChar);
            editor.SelectionColor = editor.ForeColor;
            editor.SelectionFont = editor.Font;

            string text = editor.Text;
            int hlS = sChar;
            int hlE = Math.Min(eChar, text.Length);

            int st = 0; // 0=def,1=lcm,2=bcm,3=str,4=chr,5=pre
            int ts = 0;
            char sc = '"';

            for (int i = hlS; i < hlE; i++)
            {
                char c = text[i];
                char n = (i + 1 < hlE) ? text[i + 1] : '\0';

                switch (st)
                {
                    case 0:
                        if (c == '/' && n == '/') { st = 1; ts = i; i++; }
                        else if (c == '/' && n == '*') { st = 2; ts = i; i++; }
                        else if (c == '"') { st = 3; sc = '"'; ts = i; }
                        else if (c == '\'') { st = 4; sc = '\''; ts = i; }
                        else if (c == '#' && (i == hlS || text[i - 1] == '\n')) { st = 5; ts = i; }
                        else if (char.IsDigit(c) || (c == '.' && char.IsDigit(n)))
                        {
                            int ns = i;
                            if (c == '0' && (n == 'x' || n == 'X')) { i += 2; while (i < hlE && "0123456789abcdefABCDEF".IndexOf(text[i]) >= 0) i++; }
                            else { i++; while (i < hlE && (char.IsDigit(text[i]) || text[i] == '.')) i++; }
                            if (i < hlE && "fFlL".IndexOf(text[i]) >= 0) i++;
                            SetColor(ns, i - ns, COL_NUM, false, false);
                        }
                        else if (char.IsLetter(c) || c == '_')
                        {
                            int ks = i;
                            while (i < hlE && (char.IsLetterOrDigit(text[i]) || text[i] == '_')) i++;
                            string kw = text.Substring(ks, i - ks);
                            if (KW.IndexOf("," + kw + ",") >= 0)
                                SetColor(ks, i - ks, COL_KW, true, false);
                            i--;
                        }
                        break;
                    case 1: if (c == '\n') { SetColor(ts, i - ts, COL_CMT, false, true); st = 0; } break;
                    case 2: if (c == '*' && n == '/') { i++; SetColor(ts, i - ts + 1, COL_CMT, false, true); st = 0; } break;
                    case 3:
                    case 4:
                        if (c == '\\') i++;
                        else if (c == sc) { SetColor(ts, i - ts + 1, COL_STR, false, false); st = 0; }
                        else if (c == '\n') { SetColor(ts, i - ts, COL_STR, false, false); st = 0; }
                        break;
                    case 5: if (c == '\n') { SetColor(ts, i - ts, COL_PRE, false, false); st = 0; } break;
                }
            }

            if (st == 1 || st == 2) SetColor(ts, hlE - ts, COL_CMT, false, true);
            else if (st == 3 || st == 4) SetColor(ts, hlE - ts, COL_STR, false, false);
            else if (st == 5) SetColor(ts, hlE - ts, COL_PRE, false, false);

            editor.Select(selS, selL);
            highlighting = false;
        }

        void SetColor(int start, int len, Color col, bool bold, bool italic)
        {
            if (start < 0 || len <= 0 || start + len > editor.TextLength) return;
            editor.Select(start, len);
            editor.SelectionColor = col;
            FontStyle fs = FontStyle.Regular;
            if (bold) fs |= FontStyle.Bold;
            if (italic) fs |= FontStyle.Italic;
            editor.SelectionFont = new Font(editor.Font.FontFamily, editor.Font.Size, fs);
        }

        // ── File Ops ──
        void NewFile()
        {
            if (modified && !ConfirmSave()) return;
            editor.Clear(); filePath = ""; modified = false;
            UpdateTitle(); UpdateStatus();
        }

        void OpenFile()
        {
            if (modified && !ConfirmSave()) return;
            OpenFileDialog d = new OpenFileDialog();
            d.Filter = "C/C++ (*.cpp;*.c;*.h)|*.cpp;*.c;*.h|文本 (*.txt)|*.txt|所有文件 (*.*)|*.*";
            if (d.ShowDialog() == DialogResult.OK)
            {
                try
                {
                    editor.Text = File.ReadAllText(d.FileName, Encoding.UTF8);
                    filePath = d.FileName; modified = false;
                    UpdateTitle(); DoHighlight();
                }
                catch (Exception ex) { MessageBox.Show("读取失败: " + ex.Message); }
            }
        }

        void SaveFile()
        {
            if (string.IsNullOrEmpty(filePath)) { SaveFileAs(); return; }
            try
            {
                File.WriteAllText(filePath, editor.Text, new UTF8Encoding(true));
                modified = false; UpdateTitle();
            }
            catch (Exception ex) { MessageBox.Show("保存失败: " + ex.Message); }
        }

        void SaveFileAs()
        {
            SaveFileDialog d = new SaveFileDialog();
            d.Filter = "C/C++ (*.cpp)|*.cpp|所有文件 (*.*)|*.*";
            d.DefaultExt = "cpp";
            if (d.ShowDialog() == DialogResult.OK) { filePath = d.FileName; SaveFile(); }
        }

        bool ConfirmSave()
        {
            DialogResult r = MessageBox.Show("文件已修改，是否保存？", "Starlight CodeClient",
                MessageBoxButtons.YesNoCancel, MessageBoxIcon.Question);
            if (r == DialogResult.Cancel) return false;
            if (r == DialogResult.Yes) SaveFile();
            return true;
        }

        // ── Find ──
        void DoFind()
        {
            Form dlg = new Form();
            dlg.Text = "查找"; dlg.Size = new Size(340, 120);
            dlg.FormBorderStyle = FormBorderStyle.FixedDialog;
            dlg.StartPosition = FormStartPosition.CenterParent;
            dlg.MaximizeBox = false; dlg.MinimizeBox = false;

            Label lbl = new Label(); lbl.Text = "查找:"; lbl.Location = new Point(10, 15); lbl.AutoSize = true;
            TextBox txt = new TextBox(); txt.Location = new Point(50, 12); txt.Width = 180;
            if (editor.SelectionLength > 0) txt.Text = editor.SelectedText;
            Button btnF = new Button(); btnF.Text = "查找"; btnF.Location = new Point(245, 10); btnF.Width = 60;
            Button btnC = new Button(); btnC.Text = "取消"; btnC.Location = new Point(245, 42); btnC.Width = 60;

            btnF.Click += delegate {
                string s = txt.Text;
                if (string.IsNullOrEmpty(s)) return;
                int start = editor.SelectionStart + editor.SelectionLength;
                int idx = editor.Find(s, start, RichTextBoxFinds.None);
                if (idx < 0) idx = editor.Find(s, 0, RichTextBoxFinds.None);
                if (idx >= 0) { editor.Select(idx, s.Length); editor.ScrollToCaret(); }
                else MessageBox.Show("未找到");
            };
            btnC.Click += delegate { dlg.Close(); };
            txt.KeyDown += delegate(object s, KeyEventArgs e) { if (e.KeyCode == Keys.Enter) btnF.PerformClick(); };

            dlg.Controls.AddRange(new Control[] { lbl, txt, btnF, btnC });
            dlg.ShowDialog(this);
        }

        // ── GoTo ──
        void DoGoToLine()
        {
            Form dlg = new Form();
            dlg.Text = "转到行"; dlg.Size = new Size(240, 110);
            dlg.FormBorderStyle = FormBorderStyle.FixedDialog;
            dlg.StartPosition = FormStartPosition.CenterParent;
            dlg.MaximizeBox = false; dlg.MinimizeBox = false;

            Label lbl = new Label(); lbl.Text = "行号:"; lbl.Location = new Point(10, 15); lbl.AutoSize = true;
            TextBox txt = new TextBox(); txt.Location = new Point(55, 12); txt.Width = 80;
            Button btnG = new Button(); btnG.Text = "转到"; btnG.Location = new Point(145, 10); btnG.Width = 55;
            Button btnC = new Button(); btnC.Text = "取消"; btnC.Location = new Point(145, 42); btnC.Width = 55;

            btnG.Click += delegate {
                int line;
                if (int.TryParse(txt.Text, out line) && line > 0)
                {
                    int idx = editor.GetFirstCharIndexFromLine(line - 1);
                    if (idx >= 0) { editor.Select(idx, 0); editor.ScrollToCaret(); }
                    else MessageBox.Show("行号超出范围");
                }
                dlg.Close();
            };
            btnC.Click += delegate { dlg.Close(); };
            txt.KeyDown += delegate(object s, KeyEventArgs e) { if (e.KeyCode == Keys.Enter) btnG.PerformClick(); };

            dlg.Controls.AddRange(new Control[] { lbl, txt, btnG, btnC });
            dlg.ShowDialog(this);
        }

        // ── About ──
        void DoAbout()
        {
            Form dlg = new Form();
            dlg.Text = "关于 Starlight CodeClient";
            dlg.Size = new Size(380, 200);
            dlg.FormBorderStyle = FormBorderStyle.FixedDialog;
            dlg.StartPosition = FormStartPosition.CenterParent;
            dlg.MaximizeBox = false; dlg.MinimizeBox = false;

            Label lbl1 = new Label();
            lbl1.Text = "Starlight CodeClient";
            lbl1.Font = new Font("Segoe UI", 14f, FontStyle.Bold);
            lbl1.Location = new Point(20, 20);
            lbl1.AutoSize = true;

            Label lbl2 = new Label();
            lbl2.Text = "A lightweight code editor with syntax highlighting.";
            lbl2.Location = new Point(20, 55);
            lbl2.AutoSize = true;

            Label lbl3 = new Label();
            lbl3.Text = "Copyright \u00a9 2026 Nyx_User All rights Reserved.";
            lbl3.Location = new Point(20, 85);
            lbl3.AutoSize = true;

            Label lbl4 = new Label();
            lbl4.Text = "appname: Starlight codeclient";
            lbl4.Location = new Point(20, 105);
            lbl4.AutoSize = true;

            Button btn = new Button();
            btn.Text = "确定";
            btn.Location = new Point(145, 135);
            btn.Width = 80;
            btn.Click += delegate { dlg.Close(); };

            dlg.Controls.AddRange(new Control[] { lbl1, lbl2, lbl3, lbl4, btn });
            dlg.ShowDialog(this);
        }

        // ── Zoom ──
        void Zoom(int d)
        {
            float sz = editor.Font.Size + d;
            if (sz < 6 || sz > 30) return;
            editor.Font = new Font("Consolas", sz);
            UpdateStatus(); lineNumPanel.Invalidate();
        }

        // ── Status ──
        void UpdateTitle()
        {
            string name = string.IsNullOrEmpty(filePath) ? "未命名" : Path.GetFileName(filePath);
            Text = "Starlight CodeClient - " + name + (modified ? " *" : "");
        }

        void UpdateStatus()
        {
            int line = editor.GetLineFromCharIndex(editor.SelectionStart) + 1;
            int col = editor.SelectionStart - editor.GetFirstCharIndexFromLine(line - 1) + 1;
            int total = editor.GetLineFromCharIndex(editor.TextLength) + 1;
            string wrap = editor.WordWrap ? "自动换行" : "无换行";
            statusLabel.Text = string.Format("  行 {0}, 列 {1}  |  共 {2} 行  |  缩放: {3}pt  |  {4}  |  \u00a9 2026 Nyx_User",
                line, col, total, editor.Font.Size, wrap);
        }

        void EditorKeyDown(object sender, KeyEventArgs e)
        {
            if (e.KeyCode == Keys.Tab && !e.Control && !e.Alt)
            {
                editor.SelectedText = "    ";
                e.Handled = true;
                e.SuppressKeyPress = true;
            }
        }
    }

    static class Program
    {
        [STAThread]
        static void Main()
        {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }
}
