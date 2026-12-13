using System;
using System.Buffers.Binary;
using System.IO;
using System.IO.Compression;
using System.Numerics;
using System.Runtime.CompilerServices;
using SkiaSharp;

// Scale only the final selection. Never mutate or dispose the caller's image.
// Filters: 0 = automatic, 1 = Lanczos3, 2 = Catmull-Rom bicubic, 3 = nearest.
internal static class OutputScale {
    internal const string BufferLimit = "Для этого масштаба нужно больше 128 МиБ. Уменьшите масштаб или выберите PNG и отключите копирование.";
    internal const string SizeLimit = "Снимок слишком большой. Уменьшите область или масштаб.";
    const string ReadError = "Не удалось получить пиксели.";
    const long Mi = 1024L * 1024;
    const int Lanczos = 1, Bicubic = 2, Nearest = 3;

    internal static (int Width, int Height) Validate(int width, int height, int percent, bool streaming) {
        if (percent < 100 || percent > 800) throw new ArgumentOutOfRangeException(nameof(percent));
        if (width < 1 || height < 1) throw new InvalidOperationException(ReadError);
        if (percent == 100 && !streaming) return (width,height);
        long w = (width * (long)percent + 50) / 100;
        long h = (height * (long)percent + 50) / 100;
        if (w > 65535 || h > 65535 || w * h > 512 * Mi) throw new InvalidOperationException(SizeLimit);
        if (!streaming && w * h > 128 * Mi / 4) throw new InvalidOperationException(BufferLimit);
        return ((int)w,(int)h);
    }

    // A null result means "use the original". No allocation or copy at 100%.
    internal static unsafe SKBitmap Resize(SKBitmap source, int percent, int filter) {
        if (percent == 100) return null;
        var (w,h) = Validate(source.Width,source.Height,percent,false);
        using var srgb = SKColorSpace.CreateSrgb();
        using var rows = new Resampler(source,w,h,filter,srgb);
        var result = new SKBitmap();
        try {
            if (!result.TryAllocPixels(new SKImageInfo(w,h,SKColorType.Bgra8888,rows.Alpha,srgb)))
                throw new OutOfMemoryException(SizeLimit);
            byte* pixels = (byte*)result.GetPixels();
            if (pixels == null) throw new OutOfMemoryException(SizeLimit);
            int stride = result.RowBytes;
            for (int y = 0; y < h; ++y) rows.Render(y,new Span<uint>(pixels + y * stride,w));
            result.NotifyPixelsChanged();
            return result;
        } catch {
            result.Dispose();
            throw;
        }
    }

    // Separable convolution in premultiplied sRGB. Keep the full signed lobes
    // until both passes finish, then clamp RGB to [0, alpha] for valid pixels.
    readonly struct Taps {
        internal readonly int Start;
        internal readonly float A, B, C, D, E, F;
        static double Sinc3(double x) {
            if (x == 0) return 1;
            if (Math.Abs(x) >= 3) return 0;
            double t = Math.PI * x;
            return Math.Sin(t) * Math.Sin(t/3) * 3 / (t*t);
        }
        internal Taps(int index, int src, int dst, bool lanczos) {
            double p = (index + .5) * src / dst - .5;
            int left = (int)Math.Floor(p);
            double t = p - left;
            if (lanczos) {
                Start = left - 2;
                double a=Sinc3(t+2), b=Sinc3(t+1), c=Sinc3(t), d=Sinc3(t-1), e=Sinc3(t-2), f=Sinc3(t-3);
                double inv=1/(a+b+c+d+e+f);
                A=(float)(a*inv); B=(float)(b*inv); C=(float)(c*inv);
                D=(float)(d*inv); E=(float)(e*inv); F=(float)(f*inv);
            } else {
                Start = left - 1;
                A=(float)(-.5*t*(1-t)*(1-t));
                B=(float)(1+t*t*(1.5*t-2.5));
                C=(float)(t*(.5+t*(2-1.5*t)));
                D=(float)(-.5*t*t*(1-t));
                E=F=0;
            }
        }
    }

    sealed class Resampler : IDisposable {
        readonly SKBitmap owner;
        readonly SKPixmap source;
        readonly SKImageInfo rowInfo;
        readonly int sw, sh, w, h;
        readonly uint[] input;
        readonly int[] nearest, keys;
        readonly Taps[] taps;
        readonly Vector4[][] cache;
        readonly Vector4[] padded;
        readonly bool lanczos, opaque;
        int loaded = -1;
        internal SKAlphaType Alpha => opaque ? SKAlphaType.Opaque : SKAlphaType.Premul;
        static int Closest(int index,int src,int dst) => (int)(((2L*index+1)*src)/(2L*dst));

        internal Resampler(SKBitmap bitmap,int width,int height,int filter,SKColorSpace srgb) {
            owner=bitmap;
            sw=bitmap.Width; sh=bitmap.Height; w=width; h=height;
            opaque=bitmap.AlphaType==SKAlphaType.Opaque;
            // Read only the selected width. Skia handles non-tight source row
            // strides, subsets, other channel layouts and color-space conversion.
            rowInfo=new SKImageInfo(sw,1,SKColorType.Bgra8888,Alpha,srgb);
            input=new uint[sw];
            if (filter==Nearest || (w==sw && h==sh)) {
                nearest=new int[w];
                for(int x=0;x<w;x++) nearest[x]=Closest(x,sw,w);
            } else {
                lanczos=filter==Lanczos || (filter!=Bicubic && (long)w*h<=12000000);
                taps=new Taps[w];
                for(int x=0;x<w;x++) taps[x]=new Taps(x,sw,w,lanczos);
                padded=new Vector4[sw+6];
                int count=lanczos ? 6 : 4;
                keys=new int[count];
                cache=new Vector4[count][];
                for(int i=0;i<count;i++) { keys[i]=-1; cache[i]=new Vector4[w]; }
            }
            source=bitmap.PeekPixels() ?? throw new InvalidOperationException(ReadError);
        }
        public void Dispose() {
            source.Dispose();
            GC.KeepAlive(owner);
        }
        unsafe void Read(int y) {
            if (y==loaded) return;
            fixed(uint* dst=input) {
                if(!source.ReadPixels(rowInfo,(IntPtr)dst,rowInfo.RowBytes,0,y))
                    throw new InvalidOperationException(ReadError);
            }
            loaded=y;
        }
        [MethodImpl(MethodImplOptions.AggressiveOptimization)]
        Vector4[] Row(int y) {
            y=Math.Clamp(y,0,sh-1);
            int slot=y%cache.Length;
            var row=cache[slot];
            if(keys[slot]==y) return row;
            Read(y);
            var v=padded;
            for(int i=0;i<sw;i++) {
                uint c=input[i];
                v[i+3]=new Vector4((byte)c,(byte)(c>>8),(byte)(c>>16),opaque ? 255 : (byte)(c>>24));
            }
            v[0]=v[1]=v[2]=v[3];
            v[sw+3]=v[sw+4]=v[sw+5]=v[sw+2];
            for(int x=0;x<w;x++) {
                ref readonly Taps k=ref taps[x];
                int p=k.Start+3;
                var value=v[p]*k.A+v[p+1]*k.B+v[p+2]*k.C+v[p+3]*k.D;
                if(lanczos) value+=v[p+4]*k.E+v[p+5]*k.F;
                row[x]=value;
            }
            keys[slot]=y;
            return row;
        }
        [MethodImpl(MethodImplOptions.AggressiveInlining)]
        static uint Pack(Vector4 v) {
            v=Vector4.Max(v+new Vector4(.5f),Vector4.Zero);
            v=Vector4.Min(v,new Vector4(MathF.Min(v.W,255f)));
            return (uint)v.X | ((uint)v.Y<<8) | ((uint)v.Z<<16) | ((uint)v.W<<24);
        }
        [MethodImpl(MethodImplOptions.AggressiveOptimization)]
        internal void Render(int y,Span<uint> dst) {
            if(nearest!=null) {
                Read(Closest(y,sh,h));
                uint mask=opaque ? 0xff000000u : 0;
                for(int x=0;x<w;x++) dst[x]=input[nearest[x]]|mask;
                return;
            }
            var k=new Taps(y,sh,h,lanczos);
            int p=k.Start;
            var a=Row(p); var b=Row(p+1); var c=Row(p+2); var d=Row(p+3);
            if(lanczos) {
                var e=Row(p+4); var f=Row(p+5);
                for(int x=0;x<w;x++) dst[x]=Pack(a[x]*k.A+b[x]*k.B+c[x]*k.C+d[x]*k.D+e[x]*k.E+f[x]*k.F);
            } else {
                for(int x=0;x<w;x++) dst[x]=Pack(a[x]*k.A+b[x]*k.B+c[x]*k.C+d[x]*k.D);
            }
        }
    }

    // Emit complete PNG chunks without seeking. The caller owns the output
    // stream and is responsible for removing any incomplete file on failure.
    internal static void WritePng(SKBitmap source, Stream output, int percent, int filter, int compression) {
        var (w,h)=Validate(source.Width,source.Height,percent,true);
        using var srgb=SKColorSpace.CreateSrgb();
        using var rows=new Resampler(source,w,h,filter,srgb);
        int channels=rows.Alpha==SKAlphaType.Opaque ? 3 : 4;
        using var sink=new PngSink(output,w,h,channels);
        int level=Math.Clamp(compression,0,9);
        var options=new ZLibCompressionOptions { CompressionLevel=level };
        using(var z=new ZLibStream(sink,options,true)) {
            var pixels=new uint[w];
            var raw=new byte[1+w*channels];
            var previous=new byte[raw.Length];
            var filtered=new byte[raw.Length];
            for(int y=0;y<h;y++) {
                rows.Render(y,pixels);
                ToPng(pixels,raw,channels);
                if(level==0) {
                    z.Write(raw,0,raw.Length);
                } else {
                    Filter(raw,previous,filtered,channels);
                    z.Write(filtered,0,filtered.Length);
                    (previous,raw)=(raw,previous);
                }
            }
        }
        sink.End();
    }

    // PNG stores straight alpha. Rounding before division avoids a dark bias.
    [MethodImpl(MethodImplOptions.AggressiveOptimization)]
    static void ToPng(uint[] pixels,byte[] row,int channels) {
        int i=1;
        foreach(uint c in pixels) {
            uint r=(byte)(c>>16), g=(byte)(c>>8), b=(byte)c, a=c>>24;
            if(a>0 && a<255) {
                r=(r*255+a/2)/a;
                g=(g*255+a/2)/a;
                b=(b*255+a/2)/a;
            }
            row[i++]=(byte)r;
            row[i++]=(byte)g;
            row[i++]=(byte)b;
            if(channels==4) row[i++]=(byte)a;
        }
    }

    // Estimate residuals on a sparse grid to choose Sub or Up. Both filters
    // are lossless and permit a vectorized subtraction even for long rows.
    [MethodImpl(MethodImplOptions.AggressiveOptimization)]
    static void Filter(byte[] row,byte[] prior,byte[] dst,int channels) {
        int sub=0,up=0;
        for(int j=1+channels;j<row.Length;j+=29) {
            sub+=Math.Abs(row[j]-row[j-channels]);
            up+=Math.Abs(row[j]-prior[j]);
        }
        bool vertical=up<sub;
        dst[0]=(byte)(vertical ? 2 : 1);
        byte[] other=vertical ? prior : row;
        int offset=vertical ? 0 : channels;
        int i=1+offset;
        if(!vertical) Array.Copy(row,1,dst,1,channels);
        if(Vector.IsHardwareAccelerated) {
            int n=Vector<byte>.Count;
            for(;i<=row.Length-n;i+=n)
                (new Vector<byte>(row,i)-new Vector<byte>(other,i-offset)).CopyTo(dst,i);
        }
        for(;i<row.Length;i++) dst[i]=unchecked((byte)(row[i]-other[i-offset]));
    }

    sealed class PngSink : Stream {
        readonly Stream output;
        static readonly uint[] crcTable=BuildTable();
        static uint[] BuildTable() {
            var table=new uint[256];
            for(uint i=0;i<256;i++) {
                uint c=i;
                for(int b=0;b<8;b++) c=(c&1)==0 ? c>>1 : (c>>1)^0xedb88320u;
                table[i]=c;
            }
            return table;
        }
        [MethodImpl(MethodImplOptions.AggressiveOptimization)]
        static uint Crc(uint crc,ReadOnlySpan<byte> bytes) {
            foreach(byte b in bytes) crc=(crc>>8)^crcTable[(byte)(b^crc)];
            return crc;
        }
        void Chunk(ReadOnlySpan<byte> kind,ReadOnlySpan<byte> bytes) {
            Span<byte> field=stackalloc byte[4];
            BinaryPrimitives.WriteInt32BigEndian(field,bytes.Length);
            output.Write(field);
            output.Write(kind);
            output.Write(bytes);
            BinaryPrimitives.WriteUInt32BigEndian(field,~Crc(Crc(uint.MaxValue,kind),bytes));
            output.Write(field);
        }
        internal PngSink(Stream target,int w,int h,int channels) {
            output=target;
            output.Write(stackalloc byte[]{137,80,78,71,13,10,26,10});
            Span<byte> header=stackalloc byte[13];
            BinaryPrimitives.WriteInt32BigEndian(header,w);
            BinaryPrimitives.WriteInt32BigEndian(header[4..],h);
            header[8]=8;
            header[9]=(byte)(channels==4 ? 6 : 2);
            header[10]=header[11]=header[12]=0;
            Chunk("IHDR"u8,header);
            Chunk("sRGB"u8,stackalloc byte[]{0});
        }
        internal void End() => Chunk("IEND"u8,ReadOnlySpan<byte>.Empty);
        public override void Write(byte[] b,int offset,int count) => Write(b.AsSpan(offset,count));
        public override void Write(ReadOnlySpan<byte> bytes) {
            if(!bytes.IsEmpty) Chunk("IDAT"u8,bytes);
        }
        public override void Flush() => output.Flush();
        public override bool CanRead => false;
        public override bool CanWrite => true;
        public override bool CanSeek => false;
        public override long Length => throw new NotSupportedException();
        public override long Position { get=>throw new NotSupportedException(); set=>throw new NotSupportedException(); }
        public override int Read(byte[] b,int offset,int count) => throw new NotSupportedException();
        public override long Seek(long offset,SeekOrigin origin) => throw new NotSupportedException();
        public override void SetLength(long value) => throw new NotSupportedException();
    }
}

