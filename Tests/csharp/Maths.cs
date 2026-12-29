// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using Genesis;

public class Maths : Behaviour
{
    public int done;

    void Start()
    {
        Check.Near(Vector3.Scale(new Vector3(1, 2, 3), new Vector3(2, 2, 2)), new Vector3(2, 4, 6));
        Check.Near(Vector3.ClampMagnitude(new Vector3(10, 0, 0), 2), new Vector3(2, 0, 0));
        Check.Near(Vector3.ProjectOnPlane(new Vector3(1, 1, 0), Vector3.up), new Vector3(1, 0, 0));
        Check.Near(Vector3.Reflect(new Vector3(1, -1, 0), Vector3.up), new Vector3(1, 1, 0));
        Check.Near(Vector3.Angle(Vector3.right, Vector3.up), 90f);
        Check.Near(Vector3.SignedAngle(Vector3.forward, Vector3.right, Vector3.up), -90f);

        Check.Near(Quaternion.LookRotation(Vector3.right) * Vector3.forward, Vector3.right);
        Check.Near(Quaternion.LookRotation(Vector3.up) * Vector3.forward, Vector3.up);
        Check.Near(Quaternion.FromToRotation(Vector3.up, Vector3.right) * Vector3.up, Vector3.right);
        Check.Near(Quaternion.FromToRotation(Vector3.up, Vector3.down) * Vector3.up, Vector3.down);
        Check.Near(Quaternion.Angle(Quaternion.identity, Quaternion.Euler(0, 90, 0)), 90f);
        Check.Near(Quaternion.Angle(Quaternion.identity, Quaternion.RotateTowards(Quaternion.identity, Quaternion.Euler(0, 90, 0), 30)), 30f);

        Vector2 flat = new Vector3(1, 2, 3);
        Check.That(flat == new Vector2(1, 2));

        Check.Near(Mathf.Repeat(7f, 5f), 2f);
        Check.Near(Mathf.PingPong(7f, 5f), 3f);
        Check.Near(Mathf.DeltaAngle(350f, 10f), 20f);
        Check.Near(Mathf.LerpAngle(350f, 10f, 0.5f), 360f);
        Check.Near(Mathf.InverseLerp(2f, 6f, 3f), 0.25f);
        Check.Near(Mathf.SmoothStep(0f, 10f, 0.5f), 5f);
        Check.That(Mathf.RoundToInt(2.6f) == 3 && Mathf.FloorToInt(-0.5f) == -1 && Mathf.Sign(0f) == 1f);
        Check.That(Mathf.Approximately(1f, 1.0000001f) && !Mathf.Approximately(1f, 1.1f));

        float speed = 0f, at = 0f;
        for (int i = 0; i < 100; ++i) at = Mathf.SmoothDamp(at, 10f, ref speed, 0.2f);
        Check.That(at > 9.9f && at <= 10f);

        Random.InitState(3);
        float first = Random.value;
        Random.InitState(3);
        Check.That(Random.value == first);

        for (int i = 0; i < 100; ++i)
        {
            int whole = Random.Range(0, 3);
            Check.That(whole >= 0 && whole < 3 && Random.insideUnitSphere.magnitude <= 1f);
        }

        done = 1;
    }
}
