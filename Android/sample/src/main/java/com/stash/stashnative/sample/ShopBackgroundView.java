package com.stash.stashnative.sample;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.view.View;

/** Cartoon sky, sun, clouds and three rows of outlined hills behind the Shop tab. */
final class ShopBackgroundView extends View {

  private static final int SKY_TOP = 0xFF7CC6FF;
  private static final int SKY_MID = 0xFFB7E2FF;
  private static final int SKY_BOTTOM = 0xFFFFD3A8;
  private static final int HILL_FAR = 0xFF6FB8B1;
  private static final int HILL_MID = 0xFF7ACB6A;
  private static final int HILL_NEAR = 0xFF55A848;
  private static final int OUTLINE = 0xFF1A1A1A;

  private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);
  private final Paint stroke = new Paint(Paint.ANTI_ALIAS_FLAG);

  // Built in onSizeChanged; the scene only depends on the view size.
  private Shader skyShader;
  private Shader sunGlow;
  private final Path clouds = new Path();
  private final Path[] hills = {new Path(), new Path(), new Path()};
  private final float[] hillStrokes = new float[3];
  private static final int[] HILL_COLORS = {HILL_FAR, HILL_MID, HILL_NEAR};
  private float sunX;
  private float sunY;
  private float sunRadius;
  private float sunStroke;

  ShopBackgroundView(Context context) {
    super(context);
    stroke.setStyle(Paint.Style.STROKE);
    stroke.setColor(OUTLINE);
    stroke.setStrokeJoin(Paint.Join.ROUND);
  }

  @Override
  protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
    super.onSizeChanged(width, height, oldWidth, oldHeight);
    float w = width;
    float h = height;
    final float shortest = Math.min(w, h);
    skyShader = new LinearGradient(0, 0, 0, h, new int[] {SKY_TOP, SKY_MID, SKY_BOTTOM},
        new float[] {0f, 0.65f, 1f}, Shader.TileMode.CLAMP);
    sunX = w * 0.78f;
    sunY = h * 0.18f;
    sunRadius = Math.max(1f, shortest * 0.10f);
    sunStroke = Math.max(2.5f, shortest * 0.008f);
    sunGlow = new RadialGradient(sunX, sunY, sunRadius * 1.9f, 0x8CFFE7A6, 0x00FFE7A6,
        Shader.TileMode.CLAMP);
    clouds.reset();
    addCloud(w * 0.18f, h * 0.14f, shortest * 0.07f);
    addCloud(w * 0.55f, h * 0.30f, shortest * 0.05f);
    addCloud(w * 0.85f, h * 0.48f, shortest * 0.06f);
    buildHills(0, w, h, 0.62f, 3, 0.28f, Math.max(2.5f, shortest * 0.006f), 11);
    buildHills(1, w, h, 0.76f, 4, 0.22f, Math.max(3f, shortest * 0.007f), 41);
    buildHills(2, w, h, 0.90f, 5, 0.18f, Math.max(3.5f, shortest * 0.009f), 79);
  }

  @Override
  protected void onDraw(Canvas canvas) {
    if (skyShader == null) {
      return;
    }
    fill.setShader(skyShader);
    canvas.drawRect(0, 0, getWidth(), getHeight(), fill);
    fill.setShader(sunGlow);
    canvas.drawCircle(sunX, sunY, sunRadius * 1.9f, fill);
    fill.setShader(null);
    fill.setColor(0xFFFFD86B);
    canvas.drawCircle(sunX, sunY, sunRadius, fill);
    stroke.setStrokeWidth(sunStroke);
    canvas.drawCircle(sunX, sunY, sunRadius, stroke);
    fill.setColor(0xFFFFF1B5);
    canvas.drawCircle(sunX - sunRadius * 0.35f, sunY - sunRadius * 0.35f, sunRadius * 0.28f,
        fill);
    fill.setColor(0xFFFFFFFF);
    canvas.drawPath(clouds, fill);
    for (int i = 0; i < hills.length; i++) {
      fill.setColor(HILL_COLORS[i]);
      canvas.drawPath(hills[i], fill);
      stroke.setStrokeWidth(hillStrokes[i]);
      canvas.drawPath(hills[i], stroke);
    }
  }

  private void addCloud(float cx, float cy, float r) {
    Path cloud = new Path();
    cloud.addCircle(cx - r, cy, r * 0.8f, Path.Direction.CW);
    cloud.addCircle(cx, cy - r * 0.4f, r, Path.Direction.CW);
    cloud.addCircle(cx + r, cy, r * 0.8f, Path.Direction.CW);
    cloud.addRect(cx - r, cy, cx + r, cy + r * 0.8f, Path.Direction.CW);
    clouds.op(cloud, Path.Op.UNION);
  }

  /**
   * A hill range as overlapping circles whose tops form one bumpy silhouette, like the demo's
   * painter. The seed staggers each bump's radius and height.
   */
  private void buildHills(int index, float w, float h, float crestFraction, int bumps,
      float radiusFraction, float strokeWidth, int seedOffset) {
    float crestY = h * crestFraction;
    float baseRadius = w * radiusFraction;
    float padX = baseRadius * 0.6f;
    float lane = (w + padX * 2) / Math.max(1, bumps - 1);
    Path silhouette = hills[index];
    silhouette.reset();
    for (int i = 0; i < bumps; i++) {
      int seed = (i + seedOffset) * 9301 + 49297;
      float radius = baseRadius * (0.85f + 0.45f * ((seed % 71) / 71f));
      float jitter = baseRadius * 0.15f * (((seed >> 3) % 53) / 53f - 0.5f);
      Path bump = new Path();
      bump.addCircle(-padX + i * lane, crestY + jitter + baseRadius * 0.7f, radius,
          Path.Direction.CW);
      silhouette.op(bump, Path.Op.UNION);
    }
    Path base = new Path();
    base.addRect(-padX, crestY + baseRadius * 0.7f, w + padX, h + strokeWidth, Path.Direction.CW);
    silhouette.op(base, Path.Op.UNION);
    hillStrokes[index] = strokeWidth;
  }
}
