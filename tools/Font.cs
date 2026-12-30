// Przygotowanie tablic znaków dla ekranu.
// Windows, DejaVu Sans Condensed 2.37. The generated data is included in src.
using System;
using System.IO;
using System.Drawing;
using System.Drawing.Text;
using System.Collections.Generic;
public static class DpfFont {
  public static void Main(string[] args) {
    bool dash=args.Length>0 && args[0]=="dash";
    string dest=dash?"src/s3/dash.inc":"src/s3/font.inc";
    using(var output = new StreamWriter(dest)) {
      output.WriteLine("// Generated using tools/Font.cs, see licenses/DejaVu.txt");
      foreach(int size in (dash?new int[]{11,12,23,30,36}:new int[]{14,18,26,68})) {
        using(var bitmap=new Bitmap(128,128))
        using(var g=Graphics.FromImage(bitmap))
        using(var f=new Font("DejaVu Sans Condensed", size, FontStyle.Bold, GraphicsUnit.Pixel)) {
          if(f.Name!="DejaVu Sans Condensed") throw new Exception(f.Name);
          g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
          var chars=new List<int>();
          if(size<26) {
            for(int i=32;i<127;i++) chars.Add(i);
            chars.AddRange(new int[]{176,211,243,260,261,262,263,280,281,321,322,323,324,346,347,377,378,379,380,8212});
          } else {
            foreach(char c in " ,-0123456789") chars.Add(c);
            chars.Add(8212);
          }
          if(dash) {
            if(size>=26) {chars.AddRange(new int[]{37,67,176});}
            chars.Add(916);
            chars.Sort();
          }
          var data=new List<int>();
          output.WriteLine("constexpr Glyph g"+size+"[] = {");
          foreach(int code in chars) {
            string letter=char.ConvertFromUtf32(code);
            g.Clear(Color.Black);
            g.DrawString(letter,f,Brushes.White,4,0,StringFormat.GenericTypographic);
            int w=Convert.ToInt32(g.MeasureString(letter,f,128,StringFormat.GenericTypographic).Width);
            if(code==32) w=(int)Math.Round(size*0.32);
            int a=128,b=128,c=-1,d=-1;
            for(int y=0;y<120;y++) for(int x=0;x<120;x++) {
              if(bitmap.GetPixel(x,y).R>7) {
                a=Math.Min(x,a); b=Math.Min(y,b); c=Math.Max(c,x); d=Math.Max(d,y);
              }
            }
            if(c<0) { a=4;b=0;c=3;d=-1; }
            output.WriteLine("{"+code+","+data.Count+","+w+","+(a-4)+","+b+","+(c-a+1)+","+(d-b+1)+"},");
            int last=-1,run=0;
            for(int y=b;y<=d;y++) for(int x=a;x<=c;x++) {
              int level=(bitmap.GetPixel(x,y).R+8)/17;
              if(run==16 || last!=level) {
                if(run>0) data.Add(((run-1)<<4)|last);
                run=0; last=level;
              }
              run++;
            }
            if(run>0) data.Add(((run-1)<<4)|last);
          }
          output.WriteLine("};\nconstexpr uint8_t alpha"+size+"[] = {");
          for(int k=0;k<data.Count;k++){
            output.Write(data[k]+","); if(k%34==33) output.WriteLine();
          }
          output.WriteLine("\n};");
        }
      }
    }
  }
}
