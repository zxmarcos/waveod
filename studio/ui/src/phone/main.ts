import { mount } from 'svelte';
import '../app.css';
import Phone from './Phone.svelte';
import { remote } from './store.svelte';
import { connect } from './backend';
import { loadTheme } from './theme';

loadTheme();

mount(Phone, { target: document.getElementById('app')! });
connect().then((backend) => remote.start(backend));
