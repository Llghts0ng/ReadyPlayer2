// Ready Player-2 test helper (step 5d-5): checks Minecraft's pose sender maths (StevePoseSender.java) against the
// importer's steve.glb without starting Minecraft. Runs Minecraft's own classes from the player's install: builds the
// player model and the transform stack the player renderer uses (body turn 0), names and reads every part as the sender
// does, applies the sender's frame fix, and compares each bone with the .glb's rest pose. Must print 0 differences.
// Run with scripts\pose-check.ps1 (it builds the class path). Keep in step with StevePoseSender.java.
import com.mojang.blaze3d.vertex.PoseStack;
import net.minecraft.SharedConstants; import net.minecraft.server.Bootstrap;
import net.minecraft.client.model.geom.*; import net.minecraft.client.model.geom.builders.LayerDefinition;
import de.javagl.jgltf.model.*; import de.javagl.jgltf.model.io.GltfModelReader;
import org.joml.*; import java.lang.Math; import java.lang.reflect.Field; import java.nio.file.Path; import java.util.*;
public class PoseCheck {
  static Field children; static Map<String, Matrix4f> live = new LinkedHashMap<>();
  public static void main(String[] a) throws Exception {
    SharedConstants.tryDetectVersion(); Bootstrap.bootStrap();
    children = ModelPart.class.getDeclaredField("children"); children.setAccessible(true);
    LayerDefinition def = LayerDefinitions.createRoots().get(ModelLayers.PLAYER);
    ModelPart root = def.bakeRoot();
    PoseStack ps = new PoseStack();  // what AvatarRenderer.submit does at body turn 0, scale 1
    ps.last().pose().rotateY((float) Math.PI);  // turn half round, as plain matrix maths (the same in Minecraft 26.2 and 26.3)
    ps.scale(-1, -1, 1); ps.scale(0.9375f, 0.9375f, 0.9375f); ps.translate(0, -1.501f, 0);
    visit(root, "root", ps);
    Matrix4f fix = new Matrix4f().scaling(1 / 0.9375f, -1 / 0.9375f, -1 / 0.9375f);
    GltfModel g = new GltfModelReader().read(Path.of(a[0])); float[] m = new float[16];
    double worstT = 0, worstR = 0; int n = 0;
    for (NodeModel node : g.getSkinModels().get(0).getJoints()) {
      Matrix4f sampled = new Matrix4f().set(node.computeGlobalTransform(m));
      Matrix4f sent = new Matrix4f(live.get(node.getName())).mul(fix);
      Vector3f t1 = sampled.getTranslation(new Vector3f()), t2 = sent.getTranslation(new Vector3f());
      Quaternionf q1 = sampled.getNormalizedRotation(new Quaternionf()), q2 = sent.getNormalizedRotation(new Quaternionf());
      worstT = Math.max(worstT, t1.distance(t2)); worstR = Math.max(worstR, Math.toDegrees(q1.difference(q2, new Quaternionf()).angle()));
      Vector3f sc = sent.getScale(new Vector3f()); n++;
      if (node.getName().equals("right_arm")) System.out.printf("right_arm: sampled %s sent %s scale %s det %.3f%n", t1, t2, sc, sent.determinant3x3());
    }
    System.out.printf("%d bones: worst position difference %.6f blocks, worst turn difference %.4f degrees%n", n, worstT, worstR);
  }
  static void visit(ModelPart p, String path, PoseStack ps) throws Exception {
    ps.pushPose(); p.translateAndRotate(ps); live.put(path, new Matrix4f(ps.last().pose()));
    @SuppressWarnings("unchecked") java.util.Map<String, ModelPart> kids = (java.util.Map<String, ModelPart>) children.get(p);
    for (java.util.Map.Entry<String, ModelPart> c : kids.entrySet()) visit(c.getValue(), path.equals("root") ? c.getKey() : path + "/" + c.getKey(), ps);
    ps.popPose();
  }
}
