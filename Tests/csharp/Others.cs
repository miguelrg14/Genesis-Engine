// Copyright (c) 2026 Miguel Rodriguez Gallego
// This code is released under the MIT License.

using System;
using System.Collections;
using Genesis;

// Animation, sound, scripts added while running and another scene. There is no audio device in the tests.
public class Others : Behaviour
{
    IEnumerator Start()
    {
        var fox = GameObject.Find("fox");
        Animator animator = fox.AddComponent<Animator>();

        Check.Throws<InvalidOperationException>(() => animator.SetFloat("speed", 1f));     // no graph yet
        animator.graph = "animations/fox.json";

        animator.SetFloat("speed", 3f);
        Check.Near(animator.GetFloat("speed"), 3f);
        Check.That(animator.GetInteger("speed") == 3 && animator.GetBool("speed"));
        animator.SetTrigger("look");
        Check.That(animator.GetState() == "Rest");
        animator.CrossFade("Move", 0.1f);
        Check.Throws<InvalidOperationException>(() => animator.SetFloat("look", 1f));
        Check.Throws<InvalidOperationException>(() => animator.SetTrigger("speed"));
        Check.Throws<InvalidOperationException>(() => animator.Play("Nowhere"));
        Check.Throws<InvalidOperationException>(() => animator.GetState("Tail"));

        AudioSource source = fox.AddComponent<AudioSource>();
        source.clip = "sounds/knock.wav";
        source.Play();
        source.PlayOneShot(source.clip, 0.5f);
        AudioSource.PlayClipAtPoint(source.clip, Vector3.zero);
        Audio.Play(source.clip);
        Audio.volume = 0.5f;
        Check.That(Audio.volume == 0f);
        Check.Throws<InvalidOperationException>(() => Audio.Play("sounds/none.wav"));

        Extra extra = fox.AddComponent<Extra>();
        Check.That(extra != null && extra.woken == 1 && fox.GetComponent<Extra>() == extra);
        fox.transform.SetParent(transform);
        Check.That(GetComponentInChildren<Extra>() == extra && extra.GetComponentInParent<Others>() == this);

        Destroy(extra);
        yield return null;
        Check.That(extra == null && fox.GetComponent<Extra>() == null);
        Check.That(Screen.width == 0 && !Input.isMenuOpen);

        SceneManager.LoadScene("next.json");
    }
}
