package com.homewell.app

import android.Manifest
import android.os.Build
import android.os.Bundle
import android.content.Context
import android.app.NotificationChannel
import android.app.NotificationManager
import androidx.core.app.NotificationCompat
import androidx.core.app.NotificationManagerCompat
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.animateContentSize
import androidx.compose.animation.fadeIn
import androidx.compose.animation.fadeOut
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.shadow
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.text.input.VisualTransformation
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.ViewModel
import androidx.lifecycle.viewModelScope
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import androidx.datastore.preferences.core.booleanPreferencesKey
import androidx.datastore.preferences.core.edit
import androidx.datastore.preferences.core.intPreferencesKey
import androidx.datastore.preferences.preferencesDataStore
import com.google.firebase.FirebaseApp
import com.google.firebase.auth.FirebaseAuth
import com.google.firebase.firestore.FirebaseFirestore
import com.google.firebase.firestore.ListenerRegistration
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.delay
import kotlinx.coroutines.tasks.await
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

private data class Palette(val ink: Color, val panel: Color, val panel2: Color, val mint: Color, val subtle: Color, val danger: Color, val amber: Color)
private val DarkPalette = Palette(Color(0xFF0D1420), Color(0xFF151F2D), Color(0xFF1C2A3B), Color(0xFF89A9D0), Color(0xFF9AA9BC), Color(0xFFD7797F), Color(0xFFD3B274))
private val LightPalette = Palette(Color(0xFFF2F5F9), Color(0xFFFFFFFF), Color(0xFFE7EDF4), Color(0xFF4D709B), Color(0xFF69798D), Color(0xFFB6535C), Color(0xFF916D32))
private val LocalPalette = compositionLocalOf { DarkPalette }
private val Ink @Composable get() = LocalPalette.current.ink
private val Panel @Composable get() = LocalPalette.current.panel
private val Panel2 @Composable get() = LocalPalette.current.panel2
private val Mint @Composable get() = LocalPalette.current.mint
private val Subtle @Composable get() = LocalPalette.current.subtle
private val Danger @Composable get() = LocalPalette.current.danger
private val Amber @Composable get() = LocalPalette.current.amber
private val Context.dataStore by preferencesDataStore(name = "homewell_preferences")
private val ThresholdKey = intPreferencesKey("mq2_threshold")
private val DarkKey = booleanPreferencesKey("dark_theme")

class MainActivity : ComponentActivity() {
    private val permission = registerForActivityResult(ActivityResultContracts.RequestPermission()) { }
    override fun onCreate(savedInstanceState: Bundle?) { super.onCreate(savedInstanceState)
        if (Build.VERSION.SDK_INT >= 33) permission.launch(Manifest.permission.POST_NOTIFICATIONS)
        setContent { HomeWellRoot() }
    }
}

@Composable private fun HomeWellTheme(dark: Boolean, content: @Composable () -> Unit) {
    val p = if (dark) DarkPalette else LightPalette
    val scheme = if (dark) darkColorScheme(primary = p.mint, onPrimary = p.ink, background = p.ink, surface = p.panel, onSurface = Color(0xFFEAF0F7), secondary = p.subtle, error = p.danger)
    else lightColorScheme(primary = p.mint, onPrimary = Color.White, background = p.ink, surface = p.panel, onSurface = Color(0xFF1B2939), secondary = p.subtle, error = p.danger)
    CompositionLocalProvider(LocalPalette provides p) { MaterialTheme(colorScheme = scheme, content = content) }
}

data class Reading(val temperature: Double? = null, val humidity: Double? = null, val gas: Int? = null,
                   val flame: Boolean? = null, val updatedAt: Long? = null, val online: Boolean = false)
data class AlertItem(val id: String, val title: String, val message: String, val severity: String, val read: Boolean, val at: Long)
data class UiState(val user: String? = null, val email: String = "", val reading: Reading = Reading(),
                   val alerts: List<AlertItem> = emptyList(), val loading: Boolean = false,
                    val error: String? = null, val configured: Boolean = true, val threshold: Int = 700,
                   val dark: Boolean = true, val detail: String? = null, val page: String = "home", val notificationsEnabled: Boolean = true)

class HomeViewModel : ViewModel() {
    private val _state = MutableStateFlow(UiState(configured = runCatching { FirebaseApp.getInstance() }.isSuccess))
    val state = _state.asStateFlow()
    private var readingListener: ListenerRegistration? = null
    private var alertsListener: ListenerRegistration? = null
    private var preferencesContext: Context? = null
    private val lastLocalAlert = mutableMapOf<String, Long>()
    private val auth get() = FirebaseAuth.getInstance()
    private val db get() = FirebaseFirestore.getInstance()
    init { if (_state.value.configured) auth.addAuthStateListener { a ->
        val u = a.currentUser
        _state.value = _state.value.copy(user = u?.uid, email = u?.email.orEmpty())
        if (u != null) { listen(u.uid) } else { readingListener?.remove(); alertsListener?.remove() }
    } }
    private fun listen(uid: String) {
        readingListener?.remove(); alertsListener?.remove()
        val profile = db.collection("users").document(uid)
        profile.set(mapOf("email" to auth.currentUser?.email.orEmpty(), "displayName" to auth.currentUser?.displayName.orEmpty()), com.google.firebase.firestore.SetOptions.merge()).addOnSuccessListener {
            profile.get().addOnSuccessListener { user -> _state.value = _state.value.copy(notificationsEnabled = user.getBoolean("notificationsEnabled") != false) }
        }
        readingListener = db.collection("homes").document("primary").addSnapshotListener { s, e ->
            if (e != null) { _state.value = _state.value.copy(error = "Could not load live sensor data."); return@addSnapshotListener }
            val d = s?.data ?: emptyMap<String, Any>()
            val at = (d["updatedAt"] as? com.google.firebase.Timestamp)?.toDate()?.time ?: (d["updatedAt"] as? Number)?.toLong()
            val stale = at == null || System.currentTimeMillis() - at > 120_000
            _state.value = _state.value.copy(reading = Reading(
                (d["temperature"] as? Number)?.toDouble()?.takeIf { it in -40.0..80.0 },
                (d["humidity"] as? Number)?.toDouble()?.takeIf { it in 0.0..100.0 },
                (d["gas"] as? Number)?.toInt()?.takeIf { it in 0..4095 },
                (d["flame"] as? Number)?.toInt()?.let { it == 1 }, at, at != null && !stale), error = null)
        }
        alertsListener = db.collection("users").document(uid).collection("alerts").orderBy("createdAt", com.google.firebase.firestore.Query.Direction.DESCENDING).limit(100)
            .addSnapshotListener { snap, _ -> _state.value = _state.value.copy(alerts = snap?.documents?.map { d ->
                AlertItem(d.id, d.getString("title") ?: "HomeWell alert", d.getString("message") ?: "", d.getString("severity") ?: "info", d.getBoolean("read") ?: false, d.getTimestamp("createdAt")?.toDate()?.time ?: 0L)
            }.orEmpty()) }
    }
    fun setPage(page: String) { _state.value = _state.value.copy(page = page, detail = null) }
    fun attachPreferences(context: Context) { preferencesContext = context.applicationContext }
    fun loadPreferences(context: Context) = viewModelScope.launch { val p = context.dataStore.data.first(); _state.value = _state.value.copy(threshold = p[ThresholdKey] ?: 700, dark = p[DarkKey] ?: true, notificationsEnabled = p[booleanPreferencesKey("notifications_enabled")] ?: true) }
    fun detail(sensor: String) { _state.value = _state.value.copy(detail = sensor) }
    fun closeDetail() { _state.value = _state.value.copy(detail = null) }
    fun updateThreshold(value: Int) { val v = value.coerceIn(100, 4095); _state.value = _state.value.copy(threshold = v); viewModelScope.launch { preferencesContext?.dataStore?.edit { it[ThresholdKey] = v } } }
    fun setTheme(dark: Boolean) { _state.value = _state.value.copy(dark = dark); viewModelScope.launch { preferencesContext?.dataStore?.edit { it[DarkKey] = dark } } }
    fun setNotificationsEnabled(enabled: Boolean) { _state.value = _state.value.copy(notificationsEnabled = enabled); viewModelScope.launch { preferencesContext?.dataStore?.edit { it[booleanPreferencesKey("notifications_enabled")] = enabled } } }
    fun raiseLocalAlert(context: Context, title: String, message: String, severity: String) {
        val now = System.currentTimeMillis()
        if (now - (lastLocalAlert[title] ?: 0L) < 15 * 60_000) return
        lastLocalAlert[title] = now
        val manager = context.getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        val channel = if (severity == "critical") "homewell_critical" else "homewell_alerts"
        if (Build.VERSION.SDK_INT >= 26 && manager.getNotificationChannel(channel) == null) manager.createNotificationChannel(NotificationChannel(channel, if (severity == "critical") "Critical safety alerts" else "HomeWell alerts", if (severity == "critical") NotificationManager.IMPORTANCE_HIGH else NotificationManager.IMPORTANCE_DEFAULT))
        NotificationManagerCompat.from(context).notify(title.hashCode(), NotificationCompat.Builder(context, channel).setSmallIcon(android.R.drawable.ic_dialog_alert).setContentTitle(title).setContentText(message).setStyle(NotificationCompat.BigTextStyle().bigText(message)).setAutoCancel(true).build())
        viewModelScope.launch { runCatching { auth.currentUser?.let { db.collection("users").document(it.uid).collection("alerts").add(mapOf("title" to title, "message" to message, "severity" to severity, "read" to false, "createdAt" to com.google.firebase.Timestamp.now())).await() } } }
    }
    fun reportError(message: String?) { _state.value = _state.value.copy(error = message) }
    fun signIn(email: String, pass: String) = viewModelScope.launch {
        if (email.isBlank() || !email.contains("@") || pass.isBlank()) return@launch reportError("Enter a valid email address and password.")
        authAction { auth.signInWithEmailAndPassword(email.trim(), pass).await() }
    }
    fun register(name: String, email: String, pass: String) = viewModelScope.launch {
        if (name.isBlank() || !email.contains("@") || pass.length < 8) return@launch reportError("Enter your name, a valid email, and a password of at least 8 characters.")
        authAction { val result = auth.createUserWithEmailAndPassword(email.trim(), pass).await(); result.user?.updateProfile(com.google.firebase.auth.UserProfileChangeRequest.Builder().setDisplayName(name.trim()).build())?.await() }
    }
    fun resetPassword(email: String) = viewModelScope.launch { if (!email.contains("@")) reportError("Enter your account email first.") else authAction { auth.sendPasswordResetEmail(email.trim()).await(); reportError("If this address has a HomeWell account, a reset email is on the way. Check Spam and Promotions too.") } }
    private suspend fun authAction(block: suspend () -> Unit) {
        _state.value = _state.value.copy(loading = true, error = null)
        try { block() }
        catch (e: Exception) {
            val message = when (e) {
                is com.google.firebase.FirebaseTooManyRequestsException -> "Firebase temporarily paused sign-in after repeated attempts. Wait a while before trying again."
                is com.google.firebase.FirebaseNetworkException -> "Can't reach Firebase right now. Check your internet connection and try again."
                is com.google.firebase.auth.FirebaseAuthInvalidCredentialsException -> "That email and password didn't match. Check them or use Forgot password? to reset the password."
                is com.google.firebase.auth.FirebaseAuthInvalidUserException -> "No active HomeWell account was found for that email. Check the address or create an account."
                else -> e.message?.substringBefore("[ ") ?: "Authentication failed. Please try again."
            }
            _state.value = _state.value.copy(error = message)
        } finally { _state.value = _state.value.copy(loading = false) }
    }
    fun markRead(item: AlertItem) = viewModelScope.launch { runCatching { db.collection("users").document(auth.currentUser!!.uid).collection("alerts").document(item.id).update("read", true).await() } }
    fun clearAlerts() = viewModelScope.launch { runCatching { val ref = db.collection("users").document(auth.currentUser!!.uid).collection("alerts"); ref.get().await().documents.chunked(400).forEach { batch -> db.batch().also { b -> batch.forEach { b.delete(it.reference) } }.commit().await() } } }
    fun logout() { auth.signOut() }
    override fun onCleared() { readingListener?.remove(); alertsListener?.remove() }
}

@Composable private fun HomeWellRoot(vm: HomeViewModel = viewModel()) {
    val s by vm.state.collectAsState()
    val context = LocalContext.current
    var showSplash by remember { mutableStateOf(true) }
    LaunchedEffect(Unit) { vm.attachPreferences(context); vm.loadPreferences(context) }
    LaunchedEffect(s.user, s.reading, s.notificationsEnabled) {
        if (s.user == null) return@LaunchedEffect
        if (s.notificationsEnabled) {
            val reading = s.reading
            if (reading.flame == true) vm.raiseLocalAlert(context, "CRITICAL: Flame Detected!", "HomeWell has detected a possible flame condition. Check your home immediately.", "critical")
            reading.gas?.takeIf { it > s.threshold }?.let { gas -> vm.raiseLocalAlert(context, "Warning: Gas/Smoke Sensor Alert", "The MQ-2 sensor raw signal ($gas) crossed your configured threshold. Please investigate.", "warning") }
            reading.updatedAt?.takeIf { System.currentTimeMillis() - it > 180_000 }?.let { vm.raiseLocalAlert(context, "Device offline", "HomeWell ESP32 has not updated Firebase for over 3 minutes.", "warning") }
        }
    }
    LaunchedEffect(Unit) { delay(1050); showSplash = false }
    HomeWellTheme(s.dark) {
        AnimatedVisibility(showSplash, enter = fadeIn(), exit = fadeOut()) { SplashScreen() }
        if (!showSplash) HomeWellContent(s, vm)
    }
}
@Composable private fun SplashScreen() { Column(Modifier.fillMaxSize().background(Ink), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) { Brand(); Text("Your Home. Your Safety. Always.", color = Subtle, modifier = Modifier.padding(top = 15.dp), fontSize = 13.sp) } }
@Composable private fun HomeWellContent(s: UiState, vm: HomeViewModel) {
    if (!s.configured) { ConfigScreen(); return }
    if (s.user == null) { AuthScreen(s, vm); return }
    val nav = rememberNavController()
    val currentEntry by nav.currentBackStackEntryAsState()
    val currentRoute = currentEntry?.destination?.route ?: "home"
    BackHandler(enabled = s.detail != null) { vm.closeDetail() }
    Scaffold(containerColor = Ink, topBar = { if (currentRoute == "home" && s.detail == null) {
        Surface(color = Ink.copy(alpha = .96f), modifier = Modifier.fillMaxWidth().statusBarsPadding()) {
            Surface(color = Panel.copy(alpha = .92f), shape = RoundedCornerShape(20.dp), tonalElevation = 3.dp, shadowElevation = 7.dp, modifier = Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 8.dp).border(1.dp, Color.White.copy(alpha = .055f), RoundedCornerShape(20.dp))) {
                Row(Modifier.fillMaxWidth().padding(start = 13.dp, end = 7.dp, top = 4.dp, bottom = 4.dp), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
                    Brand()
                    IconButton(onClick = { vm.setPage("settings"); nav.navigate("settings") { launchSingleTop = true } }) { Icon(Icons.Default.AccountCircle, "Account details", tint = Subtle) }
                }
            }
        }
    } }, bottomBar = { if (!currentRoute.startsWith("detail") && s.detail == null) {
        NavigationBar(
            modifier = Modifier.padding(horizontal = 14.dp, vertical = 8.dp).shadow(8.dp, RoundedCornerShape(24.dp)).clip(RoundedCornerShape(24.dp)).border(1.dp, Mint.copy(alpha = .10f), RoundedCornerShape(24.dp)),
            containerColor = Panel.copy(alpha = .58f), contentColor = Mint, tonalElevation = 0.dp
        ) {
            listOf("home" to Icons.Default.Home, "alerts" to Icons.Default.Notifications, "settings" to Icons.Default.Settings).forEach { (page, icon) ->
                NavigationBarItem(selected = currentRoute == page, onClick = { vm.setPage(page); nav.navigate(page) { popUpTo("home") { saveState = true }; launchSingleTop = true; restoreState = true } }, icon = { Icon(icon, null) }, label = { Text(page.replaceFirstChar { it.uppercase() }) }, colors = NavigationBarItemDefaults.colors(selectedIconColor = Mint, selectedTextColor = Mint, indicatorColor = Mint.copy(alpha = .14f), unselectedIconColor = Subtle, unselectedTextColor = Subtle))
            }
        }
    } }) { pad ->
        NavHost(navController = nav, startDestination = "home", modifier = Modifier.padding(top = pad.calculateTopPadding())) {
            composable("home") { if (s.detail != null) Detail(s, vm, onBack = vm::closeDetail) else Dashboard(s, vm, onDetail = vm::detail) }
            composable("alerts") { Alerts(s, vm) }
            composable("settings") { Settings(s, vm) }
        }
    }
}

@Composable private fun ConfigScreen() { Column(Modifier.fillMaxSize().background(Ink).padding(28.dp), verticalArrangement = Arrangement.Center) {
    Brand(); Spacer(Modifier.height(26.dp)); Text("Connect your HomeWell project", style = MaterialTheme.typography.headlineSmall, fontWeight = FontWeight.SemiBold)
    Spacer(Modifier.height(12.dp)); Text("Firebase is not configured for this Android app yet. Add app/google-services.json from your Firebase project, enable Email/Password Authentication and Firestore, then rebuild.", color = Subtle, lineHeight = 24.sp)
    Spacer(Modifier.height(20.dp)); Text("The ESP32 must be configured to write real sensor readings directly to Firebase. The app never shows sample readings.", color = Mint, lineHeight = 22.sp)
} }

@Composable private fun AuthScreen(s: UiState, vm: HomeViewModel) {
    var register by remember { mutableStateOf(false) }; var name by remember { mutableStateOf("") }; var email by remember { mutableStateOf("") }
    var password by remember { mutableStateOf("") }; var confirm by remember { mutableStateOf("") }; var show by remember { mutableStateOf(false) }
    Box(Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(Panel2, Ink, Ink)))) {
        Box(Modifier.align(Alignment.TopEnd).offset(x = 76.dp, y = (-72).dp).size(230.dp).clip(CircleShape).background(Mint.copy(alpha = .07f)))
        Box(Modifier.align(Alignment.BottomStart).offset(x = (-110).dp, y = 80.dp).size(260.dp).clip(CircleShape).background(Mint.copy(alpha = .045f)))
        Column(Modifier.fillMaxSize().imePadding().verticalScroll(rememberScrollState()).padding(horizontal = 24.dp, vertical = 26.dp), verticalArrangement = Arrangement.Center) {
            Surface(color = Panel.copy(alpha = .88f), shape = RoundedCornerShape(20.dp), tonalElevation = 3.dp, shadowElevation = 8.dp, modifier = Modifier.fillMaxWidth().border(1.dp, Color.White.copy(alpha = .07f), RoundedCornerShape(20.dp))) {
                Row(Modifier.padding(horizontal = 16.dp, vertical = 13.dp), verticalAlignment = Alignment.CenterVertically) { Brand() }
            }
            Spacer(Modifier.height(28.dp))
            Text("HOME SAFETY, MADE CLEAR", color = Mint, fontSize = 10.sp, letterSpacing = 1.6.sp, fontWeight = FontWeight.Bold)
            Text(if (register) "Create your account" else "Welcome back", fontSize = 29.sp, fontWeight = FontWeight.SemiBold, letterSpacing = (-.4).sp, modifier = Modifier.padding(top = 6.dp))
            Text("Your Home. Your Safety. Always.", color = Subtle, fontSize = 13.sp, modifier = Modifier.padding(top = 5.dp, bottom = 20.dp))
            Surface(color = Panel.copy(alpha = .97f), shape = RoundedCornerShape(26.dp), tonalElevation = 4.dp, shadowElevation = 16.dp, modifier = Modifier.fillMaxWidth().border(1.dp, Color.White.copy(alpha = .08f), RoundedCornerShape(26.dp)).animateContentSize()) {
                Column(Modifier.padding(20.dp), verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    Row(Modifier.fillMaxWidth().clip(RoundedCornerShape(14.dp)).background(Panel2.copy(alpha = .78f)).padding(4.dp)) {
                        listOf(false to "Log in", true to "Sign up").forEach { (isRegister, label) ->
                            Box(Modifier.weight(1f).clip(RoundedCornerShape(11.dp)).background(if (register == isRegister) Mint.copy(alpha = .18f) else Color.Transparent).clickable { register = isRegister; vm.reportError(null) }.padding(vertical = 11.dp), contentAlignment = Alignment.Center) {
                                Text(label, color = if (register == isRegister) Mint else Subtle, fontWeight = if (register == isRegister) FontWeight.SemiBold else FontWeight.Medium, fontSize = 13.sp)
                            }
                        }
                    }
                    if (register) Field("Full name", name, { name = it })
                    Field("Email address", email, { email = it })
                    OutlinedTextField(password, { password = it }, label = { Text("Password") }, singleLine = true, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(15.dp), visualTransformation = if (show) VisualTransformation.None else PasswordVisualTransformation(), colors = authFieldColors(), trailingIcon = { TextButton(onClick = { show = !show }) { Text(if (show) "Hide" else "Show") } })
                    if (register) OutlinedTextField(confirm, { confirm = it }, label = { Text("Confirm password") }, singleLine = true, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(15.dp), visualTransformation = PasswordVisualTransformation(), colors = authFieldColors())
                    if (!register) TextButton(onClick = { vm.resetPassword(email) }, modifier = Modifier.align(Alignment.End)) { Text("Forgot password?") }
                    s.error?.let { Surface(color = Danger.copy(alpha = .10f), shape = RoundedCornerShape(12.dp), modifier = Modifier.fillMaxWidth()) { Text(it, color = Danger, modifier = Modifier.padding(12.dp), fontSize = 12.sp, lineHeight = 17.sp) } }
                    Button(onClick = { if (register) { if (password != confirm) vm.reportError("Passwords do not match.") else vm.register(name, email, password) } else vm.signIn(email, password) }, enabled = !s.loading, modifier = Modifier.fillMaxWidth().height(52.dp), shape = RoundedCornerShape(15.dp), colors = ButtonDefaults.buttonColors(containerColor = Mint, contentColor = Ink)) { if (s.loading) CircularProgressIndicator(Modifier.size(20.dp), strokeWidth = 2.dp, color = Ink) else Text(if (register) "Create account" else "Log in", fontWeight = FontWeight.SemiBold) }
                }
            }
            Text("HomeWell is an academic prototype, not a certified life-safety system.", color = Subtle, fontSize = 11.sp, lineHeight = 16.sp, modifier = Modifier.padding(top = 17.dp, start = 4.dp, end = 4.dp))
        }
    }
}

@Composable private fun authFieldColors() = OutlinedTextFieldDefaults.colors(focusedBorderColor = Mint, unfocusedBorderColor = Subtle.copy(alpha = .35f), focusedLabelColor = Mint, cursorColor = Mint)

@Composable private fun Brand() { Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(11.dp)) {
    androidx.compose.foundation.Image(painterResource(R.drawable.homewell_mark), contentDescription = null, modifier = Modifier.size(44.dp).shadow(6.dp, RoundedCornerShape(15.dp)).clip(RoundedCornerShape(15.dp)))
    Column(verticalArrangement = Arrangement.spacedBy(1.dp)) { Text("HomeWell", fontWeight = FontWeight.Bold, fontSize = 20.sp, letterSpacing = (-.3).sp); Text("SMART HOME SAFETY", fontSize = 9.sp, color = Subtle, letterSpacing = 1.35.sp) }
} }
@Composable private fun Field(label: String, value: String, onChange: (String) -> Unit) { OutlinedTextField(value, onChange, label = { Text(label) }, singleLine = true, modifier = Modifier.fillMaxWidth(), shape = RoundedCornerShape(15.dp), colors = authFieldColors()) }

@Composable private fun Dashboard(s: UiState, vm: HomeViewModel, modifier: Modifier = Modifier, onDetail: (String) -> Unit) {
    val r = s.reading; val flame = r.flame == true; val gasAlert = r.gas?.let { it > s.threshold } == true
    val complete = r.temperature != null && r.humidity != null && r.gas != null && r.flame != null
    val statusColor = when { flame -> Danger; gasAlert -> Amber; !r.online -> Subtle; !complete -> Amber; else -> Mint }
    val statusTitle = when { flame -> "Flame detected"; gasAlert -> "Elevated gas sensor"; !r.online -> "Device is offline"; !complete -> "Waiting for sensors"; else -> "Home status is clear" }
    val statusMessage = when { flame -> "Check your home immediately."; gasAlert -> "Raw MQ-2 signal is ${r.gas}. Check the area."; !r.online -> "Last update ${formatTime(r.updatedAt)}"; !complete -> "Some sensor readings are still missing."; else -> "No active sensor alerts right now." }
    LazyColumn(modifier.fillMaxSize().background(Ink), contentPadding = PaddingValues(start = 20.dp, end = 20.dp, top = 16.dp, bottom = 112.dp), verticalArrangement = Arrangement.spacedBy(14.dp)) {
        item { Column(verticalArrangement = Arrangement.spacedBy(4.dp)) { Text("GOOD ${greeting().uppercase()}", color = Mint, letterSpacing = 1.5.sp, fontSize = 10.sp, fontWeight = FontWeight.Bold); Text("Home overview", fontSize = 29.sp, fontWeight = FontWeight.SemiBold, letterSpacing = (-.5).sp); Text("A quick look at your home's environment.", color = Subtle, fontSize = 13.sp) } }
        item { Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth().clip(RoundedCornerShape(16.dp)).background(Panel).padding(14.dp)) {
            Box(Modifier.size(9.dp).clip(CircleShape).background(if (r.online) Mint else Danger)); Spacer(Modifier.width(10.dp)); Column(Modifier.weight(1f)) { Text("HomeWell ESP32", fontWeight = FontWeight.SemiBold, fontSize = 13.sp); Text(if (r.online) "Connected · live updates" else "Offline · showing last reading", color = Subtle, fontSize = 11.sp) }
            Text(if (r.online) "ONLINE" else "OFFLINE", color = if (r.online) Mint else Danger, fontSize = 10.sp, letterSpacing = .8.sp, fontWeight = FontWeight.Bold)
        } }
        item { Surface(color = if (flame) Color(0xFF3A1E27) else if (gasAlert) Color(0xFF332A1B) else Panel, shape = RoundedCornerShape(22.dp), modifier = Modifier.fillMaxWidth()) {
            Row(Modifier.padding(18.dp), verticalAlignment = Alignment.CenterVertically) { Box(Modifier.size(44.dp).clip(CircleShape).background(statusColor.copy(alpha = .14f)), contentAlignment = Alignment.Center) { Icon(if (flame || gasAlert) Icons.Default.Warning else if (complete && r.online) Icons.Default.VerifiedUser else Icons.Default.Info, null, tint = statusColor, modifier = Modifier.size(23.dp)) }; Spacer(Modifier.width(13.dp)); Column { Text("SAFETY STATUS", color = Subtle, fontSize = 10.sp, letterSpacing = 1.2.sp, fontWeight = FontWeight.SemiBold); Text(statusTitle, fontWeight = FontWeight.Bold, color = statusColor, fontSize = 17.sp); Text(statusMessage, color = Subtle, fontSize = 12.sp) } }
        } }
        item { Column(verticalArrangement = Arrangement.spacedBy(3.dp)) { Text("Your environment", fontSize = 18.sp, fontWeight = FontWeight.SemiBold); Text("Tap a card for sensor details", color = Subtle, fontSize = 12.sp) } }
        item { Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) { SensorCard("TEMPERATURE", r.temperature?.let { "%.1f".format(it) } ?: "--", "°C", "DHT22 · ${if (r.temperature == null) "Waiting for data" else tempStatus(r.temperature)}", Mint, { onDetail("Temperature") }, Modifier.weight(1f)); SensorCard("HUMIDITY", r.humidity?.let { "%.0f".format(it) } ?: "--", "%", "DHT22 · ${if (r.humidity == null) "Waiting for data" else humidStatus(r.humidity)}", Color(0xFF8BC7FF), { onDetail("Humidity") }, Modifier.weight(1f)) } }
        item { Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) { SensorCard("GAS & SMOKE", r.gas?.toString() ?: "--", "ADC", "MQ-2 · raw data, not PPM", if (gasAlert) Amber else Color(0xFFC5A0FF), { onDetail("Gas & smoke") }, Modifier.weight(1f)); SensorCard("FLAME", if (r.flame == true) "DETECTED" else if (r.flame == false) "SAFE" else "--", "", "Digital input · active LOW", if (flame) Danger else Mint, { onDetail("Flame detection") }, Modifier.weight(1f)) } }
        item { Column(Modifier.fillMaxWidth().clip(RoundedCornerShape(18.dp)).background(Panel).padding(16.dp)) { Text("LATEST UPDATE", color = Subtle, fontSize = 10.sp, letterSpacing = 1.2.sp); Spacer(Modifier.height(5.dp)); Text(formatTime(r.updatedAt), fontWeight = FontWeight.Medium); Text(if (r.online) "Sensor data is current" else "Readings may be stale or unavailable", color = Subtle, fontSize = 12.sp) } }
        item { Text("Academic IoT prototype. Not a certified fire alarm or gas detector. Alerts may be delayed or unavailable.", color = Subtle, fontSize = 11.sp, lineHeight = 16.sp) }
    }
}
@Composable private fun SensorCard(title: String, value: String, unit: String, note: String, tint: Color, click: () -> Unit, modifier: Modifier = Modifier) {
    Column(modifier.clip(RoundedCornerShape(20.dp)).background(Panel).clickable(onClick = click).padding(12.dp).heightIn(min = 122.dp)) {
        Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) { Text(title, color = Subtle, fontSize = 9.sp, letterSpacing = .9.sp, fontWeight = FontWeight.SemiBold); Box(Modifier.size(8.dp).clip(CircleShape).background(tint.copy(alpha = .8f))) }; Spacer(Modifier.height(10.dp)); Row(verticalAlignment = Alignment.Bottom) { Text(value, color = tint, fontSize = if (value == "DETECTED") 20.sp else 29.sp, fontWeight = FontWeight.SemiBold, maxLines = 1); if (unit.isNotEmpty()) Text(" $unit", color = Subtle, fontSize = 11.sp, modifier = Modifier.padding(bottom = 4.dp)) }; Spacer(Modifier.weight(1f)); Row(verticalAlignment = Alignment.CenterVertically) { Box(Modifier.size(6.dp).clip(CircleShape).background(tint)); Spacer(Modifier.width(7.dp)); Text(note, color = Subtle, fontSize = 10.sp, lineHeight = 14.sp, maxLines = 2) }
    }
}

@Composable private fun Detail(s: UiState, vm: HomeViewModel, modifier: Modifier = Modifier, onBack: () -> Unit) {
    val r = s.reading; val name = s.detail.orEmpty()
    val value = when(name) { "Temperature" -> r.temperature?.let { "%.1f °C".format(it) } ?: "--"; "Humidity" -> r.humidity?.let { "%.0f%%".format(it) } ?: "--"; "Gas & smoke" -> r.gas?.toString() ?: "--"; else -> if (r.flame == null) "--" else if (r.flame) "FLAME DETECTED" else "SAFE" }
    Column(modifier.fillMaxSize().verticalScroll(rememberScrollState()).background(Ink).padding(20.dp)) {
        IconButton(onClick = onBack) { Icon(Icons.Default.ArrowBack, "Back") }
        Text(name, fontSize = 28.sp, fontWeight = FontWeight.SemiBold)
        Text("Sensor detail", color = Subtle)
        Spacer(Modifier.height(24.dp))
        Surface(color = Panel, shape = RoundedCornerShape(24.dp), modifier = Modifier.fillMaxWidth()) {
            Column(Modifier.padding(22.dp)) {
                Text("CURRENT READING", color = Subtle, fontSize = 11.sp, letterSpacing = 1.4.sp)
                Text(value, fontSize = 34.sp, fontWeight = FontWeight.SemiBold, color = if (name == "Flame detection" && r.flame == true) Danger else Mint, modifier = Modifier.padding(vertical = 15.dp))
                Text(if (r.online) "Connected · updated ${formatTime(r.updatedAt)}" else "Unavailable · last update ${formatTime(r.updatedAt)}", color = Subtle)
            }
        }
        if (name == "Gas & smoke") Text("MQ-2 value is raw ADC data (0–4095), not a confirmed gas concentration or PPM.", color = Amber, modifier = Modifier.padding(top = 18.dp), lineHeight = 20.sp)
    }
}

@Composable private fun Alerts(s: UiState, vm: HomeViewModel, modifier: Modifier = Modifier) {
    Column(modifier.fillMaxSize().background(Ink).padding(horizontal = 20.dp)) {
        Row(Modifier.fillMaxWidth().padding(top = 22.dp, bottom = 12.dp), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) { Text("Notifications", fontSize = 25.sp, fontWeight = FontWeight.SemiBold); TextButton(onClick = vm::clearAlerts) { Text("Clear all") } }
        if (s.alerts.isEmpty()) Column(Modifier.fillMaxWidth().weight(1f), horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.Center) { Icon(Icons.Default.NotificationsNone, null, tint = Subtle, modifier = Modifier.size(42.dp)); Text("You're all caught up", fontWeight = FontWeight.Medium, modifier = Modifier.padding(top = 12.dp)); Text("Safety alerts will appear here.", color = Subtle) }
        else LazyColumn(verticalArrangement = Arrangement.spacedBy(10.dp), contentPadding = PaddingValues(bottom = 112.dp)) { items(s.alerts, key = { it.id }) { item -> Surface(color = Panel, shape = RoundedCornerShape(18.dp), modifier = Modifier.fillMaxWidth().clickable { vm.markRead(item) }) { Row(Modifier.padding(15.dp), verticalAlignment = Alignment.Top) { Box(Modifier.padding(top = 5.dp).size(9.dp).clip(CircleShape).background(if (item.severity == "critical") Danger else if (item.severity == "warning") Amber else Mint)); Spacer(Modifier.width(12.dp)); Column(Modifier.weight(1f)) { Text(item.title, fontWeight = FontWeight.SemiBold); Text(item.message, color = Subtle, fontSize = 13.sp, lineHeight = 18.sp, modifier = Modifier.padding(top = 4.dp)); Text(formatTime(item.at), color = Subtle, fontSize = 11.sp, modifier = Modifier.padding(top = 8.dp)) }; if (!item.read) Box(Modifier.size(7.dp).clip(CircleShape).background(Mint)) } } } }
    }
}

@Composable private fun Settings(s: UiState, vm: HomeViewModel, modifier: Modifier = Modifier) {
    LazyColumn(modifier.fillMaxSize().background(Ink), contentPadding = PaddingValues(start = 20.dp, top = 20.dp, end = 20.dp, bottom = 112.dp), verticalArrangement = Arrangement.spacedBy(13.dp)) {
        item { Text("Settings", fontSize = 27.sp, fontWeight = FontWeight.SemiBold); Text("Your account and device", color = Subtle) }
        item { Surface(color = Panel, shape = RoundedCornerShape(20.dp), modifier = Modifier.fillMaxWidth()) { Row(Modifier.padding(17.dp), verticalAlignment = Alignment.CenterVertically) { Icon(Icons.Default.AccountCircle, null, tint = Mint, modifier = Modifier.size(38.dp)); Spacer(Modifier.width(13.dp)); Column { Text("HomeWell account", fontWeight = FontWeight.SemiBold); Text(FirebaseAuth.getInstance().currentUser?.displayName ?: s.email, color = Subtle, fontSize = 13.sp) } } } }
        item { Surface(color = Panel, shape = RoundedCornerShape(20.dp)) { Column(Modifier.padding(17.dp)) { Text("APPEARANCE", color = Subtle, fontSize = 11.sp, letterSpacing = 1.2.sp); Row(verticalAlignment = Alignment.CenterVertically) { Text("Dark theme", modifier = Modifier.weight(1f)); Switch(s.dark, vm::setTheme) } } } }
        item { Surface(color = Panel, shape = RoundedCornerShape(20.dp)) { Column(Modifier.padding(17.dp)) { Text("LOCAL ALERTS", color = Subtle, fontSize = 11.sp, letterSpacing = 1.2.sp); Row(verticalAlignment = Alignment.CenterVertically) { Column(Modifier.weight(1f)) { Text("In-app notifications"); Text("Works while HomeWell is open", color = Subtle, fontSize = 12.sp) }; Switch(s.notificationsEnabled, vm::setNotificationsEnabled) } } } }
        item { Surface(color = Panel, shape = RoundedCornerShape(20.dp)) { Column(Modifier.padding(17.dp)) { Text("DASHBOARD MQ-2 WARNING", color = Subtle, fontSize = 11.sp, letterSpacing = 1.2.sp); Text("${s.threshold} raw ADC", color = Amber, fontWeight = FontWeight.SemiBold); Slider(s.threshold.toFloat(), { vm.updateThreshold(it.toInt()) }, valueRange = 100f..4095f, steps = 39); Text("This controls the on-device warning. Server push threshold is managed in Firebase (default 700). Raw ADC is not PPM.", color = Subtle, fontSize = 12.sp, lineHeight = 17.sp) } } }
        item { Surface(color = Panel, shape = RoundedCornerShape(20.dp)) { Column(Modifier.padding(17.dp)) { Text("DEVICE", color = Subtle, fontSize = 11.sp, letterSpacing = 1.2.sp); Text("HomeWell ESP32 · Firebase", modifier = Modifier.padding(top = 8.dp)); Text("Direct Firestore connection", color = Subtle, fontSize = 12.sp) } } }
        item { TextButton(onClick = vm::logout, modifier = Modifier.fillMaxWidth()) { Icon(Icons.Default.Logout, null); Spacer(Modifier.width(8.dp)); Text("Log out", color = Danger) } }
        item { Text("Academic IoT prototype only. It is not a certified fire alarm, gas detector, or life-safety system. Network, sensor, cloud, or permission failures may delay alerts.", color = Subtle, fontSize = 11.sp, lineHeight = 16.sp) }
    }
}

private fun greeting() = when (java.time.LocalTime.now().hour) { in 5..11 -> "morning"; in 12..16 -> "afternoon"; else -> "evening" }
private fun formatTime(time: Long?): String = if (time == null) "Waiting for first sensor update" else SimpleDateFormat("MMM d, h:mm a", Locale.getDefault()).format(Date(time))
private fun tempStatus(v: Double) = when { v >= 40 -> "High"; v < 10 -> "Low"; else -> "Normal" }
private fun humidStatus(v: Double) = when { v > 70 -> "High"; v < 25 -> "Low"; else -> "Normal" }
